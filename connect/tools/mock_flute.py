#!/usr/bin/env python3
"""Flute GameLink v1 site mock (PROTOCOL.md) for testing the filterscript without a site.

    python3 tools/mock_flute.py --port 18080 [--token flute_srv_<48 hex>]
                                [--tls-cert cert.pem --tls-key key.pem]

- Checks the key id and the request signature (nonce included) exactly as the site does and signs every answer to
  a known key (§1.2a, §1.5). A request with an Authorization header gets the plain 401, as from the site.
- Test hooks: POST /test/queue (a list of commands, ids assigned by the mock), GET /test/state (everything the
  plugin sent), POST /test/config ({"big_menu": true, "fail_next": 500, "restart_next": 2, "tamper_next": 1, ...}).
  restart_next answers that many requests with the site's plain-text 503 + X-Flute-Restarting; tamper_next changes
  the next signed answer after signing it.
- /accounts/link takes TESTCODE (already linked) and PENDCODE (claimed, waiting for the owner).
"""
import argparse, hashlib, hmac, itertools, json, ssl, threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, unquote, urlsplit

ARGS = None
IDS = itertools.count(1)
LOCK = threading.Lock()
SEEN = set()
STATE = {"requests": [], "syncs": [], "acks": [], "events": [], "queue": [], "bad_signatures": 0,
         "signed_requests": 0, "bearer_requests": 0, "keyed_requests": 0, "menu_actions": [], "links": []}
CONFIG = {"big_menu": False, "fail_next": 0, "restart_next": 0, "tamper_next": 0, "server_id": 7, "menu_version": "v1"}
TOGGLE = {"value": False}


def menu():
    shop = [{"id": "shop.vip30", "type": "button", "label": "VIP на 30 дней", "label_short": "VIP 30 дней",
             "price": {"amount": 49.9, "currency": "RUB"}, "price_label": "49.9 ₽",
             "action": {"type": "confirm", "text": "Купить VIP за 49.90 ₽?"}, "disabled": False},
            {"id": "shop.sold_out", "type": "button", "label": "Sold out", "label_short": "Sold out",
             "disabled": True, "reason": "Нет в наличии", "action": {"type": "command"}}]
    if CONFIG["big_menu"]:
        shop += [{"id": f"shop.item{i}", "type": "button", "label": f"Товар номер {i} с длинным названием 🎁",
                  "label_short": f"Товар {i}", "price_label": f"{i}.50 ₽", "action": {"type": "command"},
                  "disabled": False} for i in range(400)]
    return {"id": "root", "type": "page", "label": "Меню сайта", "label_short": "Меню", "items": [
        {"id": "core.profile", "type": "page", "label": "Profile", "label_short": "Profile", "icon": "user", "items": [
            {"id": "core.profile.balance", "type": "info", "label": "Баланс: 120.5 ₽", "label_short": "Баланс: 120.5 ₽"},
            {"id": "core.profile.login", "type": "button", "label": "Sign in on the site", "label_short": "Sign in",
             "action": {"type": "open_url", "mode": "hint"}, "disabled": False}]},
        {"id": "shop", "type": "page", "label": "Магазин", "label_short": "Магазин", "items": shop},
        {"id": "core.settings", "type": "page", "label": "Settings", "label_short": "Settings", "items": [
            {"id": "settings.notify", "type": "toggle", "label": "Notifications", "label_short": "Notifications",
             "value": TOGGLE["value"]}]},
    ]}


def envelope(data=None, errors=None):
    return {"data": data, "meta": {}, "errors": errors or []}


def key():
    return hashlib.sha256(ARGS.token.encode()).hexdigest().encode()


def key_id():
    return hashlib.sha256(key()).hexdigest()[:32]


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *a):
        pass

    def reply(self, status, payload):
        nonce = self.headers.get("X-Flute-Nonce")
        if getattr(self, "known", False):
            signed = json.dumps(payload, ensure_ascii=False)
            msg = f"response\n{nonce or ''}\n{status}\n{hashlib.sha256(signed.encode()).hexdigest()}".encode()
            if getattr(self, "tamper", False):
                signed = signed.replace('"next_sync": 2', '"next_sync": 3')
            payload = {"signed": signed, "signature": "sha256=" + hmac.new(key(), msg, hashlib.sha256).hexdigest()}
        raw = json.dumps(payload, ensure_ascii=False).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def error(self, status, code, message="", details=None):
        err = {"code": code, "message": message or code}
        if details:
            err["details"] = details
        self.reply(status, envelope(None, [err]))

    def check_signature(self, body):
        ts, sig = self.headers.get("X-Flute-Timestamp"), self.headers.get("X-Flute-Signature")
        if not ts or not sig or not ts.isdigit() or abs(int(ts) / 1000 - time.time()) > 60 or (ts, sig) in SEEN:
            return False
        nonce = self.headers.get("X-Flute-Nonce") or ""
        msg = f"{ts}\n{self.command}\n{self.path}\n{hashlib.sha256(body).hexdigest()}\n{nonce}".encode()
        ok = hmac.compare_digest(sig, "sha256=" + hmac.new(key(), msg, hashlib.sha256).hexdigest())
        if ok:
            SEEN.add((ts, sig))
        return ok

    def test_hook(self, path, body):
        if path == "/test/state":
            with LOCK:
                return self.reply(200, STATE)
        data = json.loads(body or b"null")
        with LOCK:
            if path == "/test/queue":
                for cmd in data:
                    full = {"id": next(IDS), "claim_token": "ct" + str(time.time_ns())[-8:], "kind": "raw",
                            "command": None, "action": None, "args": {}, "player": None, "require_online": False,
                            "delay": 0, "expires_at": None, "attempt": 1}
                    full.update(cmd)
                    STATE["queue"].append(full)
                return self.reply(200, {"queued": len(data)})
            if path == "/test/config":
                CONFIG.update(data)
                return self.reply(200, CONFIG)
        return self.reply(404, {})

    def handle_any(self):
        body = self.rfile.read(int(self.headers.get("Content-Length") or 0))
        url = urlsplit(self.path)
        if url.path.startswith("/test/"):
            return self.test_hook(url.path, body)
        bearer = self.headers.get("Authorization")
        self.known = bearer is None and self.headers.get("X-Flute-Key") == key_id()
        sig_ok = self.check_signature(body)
        try:
            data = json.loads(body) if body else {}
        except ValueError:
            data = None
        with LOCK:
            STATE["requests"].append({"method": self.command, "path": self.path, "signature_ok": sig_ok,
                                      "nonce": self.headers.get("X-Flute-Nonce"), "bytes": len(body),
                                      "non_ascii": any(b > 0x7F for b in body), "at": time.time(),
                                      "failed": CONFIG["fail_next"] or (503 if CONFIG["restart_next"] else 0)})
            if sig_ok:
                STATE["signed_requests"] += 1
            if bearer is not None:
                STATE["bearer_requests"] += 1
            if self.known:
                STATE["keyed_requests"] += 1
            if sig_ok is False:
                STATE["bad_signatures"] += 1
            fail, CONFIG["fail_next"] = CONFIG["fail_next"], 0
            restart, CONFIG["restart_next"] = CONFIG["restart_next"], max(0, CONFIG["restart_next"] - 1)
            self.tamper, CONFIG["tamper_next"] = bool(CONFIG["tamper_next"]), 0
        if not self.known:
            return self.error(401, "unauthorized")
        if sig_ok is False:
            return self.error(401, "invalid_signature")
        if restart:
            raw = "The site is restarting to apply changes.".encode()
            self.send_response(503)
            self.send_header("Retry-After", "1")
            self.send_header("X-Flute-Restarting", "1")
            self.send_header("Content-Type", "text/plain; charset=utf-8")
            self.send_header("Content-Length", str(len(raw)))
            self.end_headers()
            return self.wfile.write(raw)
        if fail:
            return self.error(fail, "server_error" if fail >= 500 else "too_many_requests")
        if data is None:
            return self.error(400, "bad_request", "malformed JSON")
        prefix = ARGS.prefix + "/api/v1/link"
        if not url.path.startswith(prefix):
            return self.error(404, "not_found")
        path = url.path[len(prefix):]
        query = parse_qs(url.query)

        if path == "/sync" and self.command == "POST":
            events = data.get("events", [])
            with LOCK:
                STATE["syncs"].append(data)
                STATE["acks"].extend(data.get("acks", []))
                STATE["events"].extend(events)
                limit = int(data.get("max_commands") or 50)
                commands, STATE["queue"] = STATE["queue"][:limit], STATE["queue"][limit:]
            return self.reply(200, envelope({
                "server_id": CONFIG["server_id"], "server_time": time.strftime("%Y-%m-%dT%H:%M:%S+00:00", time.gmtime()),
                "next_sync": 2, "maintenance": False,
                "events": {"accepted": len(events), "duplicates": 0, "rejected": []},
                "commands": commands, "data": {}, "menu_enabled": True, "menu_version": CONFIG["menu_version"]}))
        if path == "/commands/ack" and self.command == "POST":
            acks = data.get("acks", [])
            with LOCK:
                STATE["acks"].extend(acks)
            return self.reply(200, envelope({"results": [{"id": a.get("id"), "status": a.get("status")} for a in acks]}))
        if path == "/events" and self.command == "POST":
            events = data.get("events", [])
            with LOCK:
                STATE["events"].extend(events)
            return self.reply(200, envelope({"accepted": len(events), "duplicates": 0, "rejected": []}))
        if path == "/accounts/link" and self.command == "POST":
            with LOCK:
                STATE["links"].append(data)
            code = str(data.get("code", "")).upper()
            if code == "PENDCODE":
                return self.reply(200, envelope({"user_id": 5, "name": "Тестер", "linked": False, "pending": True,
                                                 "message": "Почти готово! Подтвердите привязку на сайте.",
                                                 "profile_url": "https://example.test/u/5"}))
            if code != "TESTCODE":
                return self.error(422, "link_code_invalid", "Код неверный или истёк.")
            return self.reply(200, envelope({"user_id": 5, "name": "Тестер", "linked": True, "pending": False}))
        if path == "/accounts/login-url" and self.command == "POST":
            return self.reply(200, envelope({"url": "https://example.test/link/login/abc123",
                                             "expires_at": "2099-01-01T00:00:00+00:00"}))
        if path.startswith("/players/") and self.command == "GET":
            ident = unquote(path[len("/players/"):])
            kind, _, value = ident.partition(":")
            return self.reply(200, envelope({"identity": {"type": kind, "value": value}, "linked": True, "user_id": 5,
                                             "name": "Тестер", "roles": [], "balance": 120.5, "currency": "RUB",
                                             "banned": False}))
        if path == "/menu" and self.command == "GET":
            with LOCK:
                STATE["menu_queries"] = STATE.get("menu_queries", []) + [query]
            return self.reply(200, envelope({"enabled": True, "version": CONFIG["menu_version"], "root": menu()}))
        if path == "/menu/action" and self.command == "POST":
            item, payload = data.get("item_id"), data.get("payload") or {}
            with LOCK:
                STATE["menu_actions"].append(data)
            if item == "shop.vip30" and not payload.get("confirmed"):
                return self.reply(200, envelope({"result": "confirm", "confirm": {"text": "Купить VIP за 49.90 ₽?"}}))
            if item == "settings.notify":
                TOGGLE["value"] = bool(payload.get("value"))
                return self.reply(200, envelope({"result": "ok", "message": "Сохранено", "refresh": True}))
            if item == "core.profile.login":
                return self.reply(200, envelope({"result": "ok", "open_url": {"url": "https://example.test/link/login/xyz", "mode": "hint"}}))
            if item == "shop.vip30":
                return self.reply(200, envelope({"result": "ok", "message": "Куплено!", "notify": {"title": "Магазин", "text": "VIP 30 дней"}, "refresh": True}))
            return self.error(404, "unknown_menu_item")
        return self.error(404, "not_found")

    do_GET = do_POST = handle_any


def main():
    global ARGS
    p = argparse.ArgumentParser()
    p.add_argument("--port", type=int, default=18080)
    p.add_argument("--token", default="flute_srv_" + "0" * 48)
    p.add_argument("--prefix", default="", help="sub-directory the site lives in, e.g. /flute")
    p.add_argument("--tls-cert", help="serve HTTPS with this certificate (PEM)")
    p.add_argument("--tls-key")
    ARGS = p.parse_args()
    server = ThreadingHTTPServer(("127.0.0.1", ARGS.port), Handler)
    if ARGS.tls_cert:
        ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        ctx.load_cert_chain(ARGS.tls_cert, ARGS.tls_key)
        server.socket = ctx.wrap_socket(server.socket, server_side=True)
    server.serve_forever()


if __name__ == "__main__":
    main()
