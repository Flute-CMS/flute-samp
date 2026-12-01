#!/usr/bin/env python3
"""Drives and checks the end-to-end run against tools/mock_flute.py (tools/integration.sh).
usage: verify_integration.py <mock-url> <server-log> <ini-path> <timeout-seconds>"""
import json, sys, time, urllib.request

MOCK, LOG, INI, TIMEOUT = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4])
IDENT = {"type": "samp", "value": "main:test_player[1]"}
PLAYER = {"identity": IDENT, "name": "Test_Player[1]"}


def call(path, body=None):
    req = urllib.request.Request(MOCK + path, data=None if body is None else json.dumps(body).encode(),
                                 method="GET" if body is None else "POST")
    with urllib.request.urlopen(req, timeout=5) as resp:
        return json.loads(resp.read())


def log():
    try:
        with open(LOG, encoding="cp1251", errors="replace") as f:
            return f.read()
    except FileNotFoundError:
        return ""


def wait(what, check, timeout=40):
    deadline = time.time() + timeout
    while time.time() < deadline:
        st = call("/test/state")
        if check(st):
            return st
        time.sleep(1)
    print(f"[FAIL] timed out waiting for {what}", flush=True)
    return call("/test/state")


def acks(st):
    out = {}
    for a in st["acks"]:
        out.setdefault(a["id"], []).append(a)
    return out


def player_online(st):
    return any(p.get("identity") == IDENT for s in st["syncs"] if s.get("full") for p in s.get("players", []))


def syncs_after(n):
    return [r for r in call("/test/state")["requests"][n:] if r["path"].endswith("/sync")]


def from_failure(requests, status):
    """The failed request and the ones after it: a sync may slip in between reading the count and the config call."""
    for i, r in enumerate(requests):
        if r["failed"] == status:
            return requests[i:]
    return []


def check_resilience():
    """Answers changed on the way, a restarting site, a 500 and a 429, one at a time between syncs."""
    out = []
    n = len(call("/test/state")["requests"])
    call("/test/queue", [{"id": 20, "kind": "raw", "command": "echo FLUTE-TAMPERED"}])
    call("/test/config", {"tamper_next": 1})
    time.sleep(12)
    out.append(("changed answer refused, nothing run", "FLUTE-TAMPERED" not in log() and "bad_signature" in log()
                and len(syncs_after(n)) >= 2, None))

    n = len(call("/test/state")["requests"])
    call("/test/config", {"restart_next": 2})
    time.sleep(8)
    tries = syncs_after(n)[:3]
    out.append(("503 restarting: the same body sent again", len(tries) == 3 and len({r["bytes"] for r in tries}) == 1
                and tries[2]["at"] - tries[0]["at"] < 4 and "Sync failed: 503" not in log(), tries))

    n = len(call("/test/state")["requests"])
    call("/test/config", {"fail_next": 500})
    time.sleep(10)
    after = from_failure(syncs_after(n), 500)
    out.append(("500: backs off 5 s", len(after) >= 2 and after[1]["at"] - after[0]["at"] >= 4.5,
                [round(r["at"] - after[0]["at"], 1) for r in after]))

    n = len(call("/test/state")["requests"])
    call("/test/config", {"fail_next": 429})
    time.sleep(16)
    after = from_failure(syncs_after(n), 429)
    out.append(("429: waits a minute", len(after) == 1, [round(r["at"] - after[0]["at"], 1) for r in after]))
    return out


def main():
    call("/test/config", {"big_menu": True})
    call("/test/queue", [
        {"id": 1, "kind": "raw", "command": "echo FLUTE-RAW-OK"},
        {"id": 2, "kind": "action", "action": "message.broadcast", "args": {"text": "Привет всем"}},
        {"id": 3, "kind": "action", "action": "teleport.somewhere", "args": {}},
        {"id": 4, "kind": "raw", "command": "exit"},
        {"id": 5, "kind": "raw", "command": "echo FLUTE-EXPIRED", "expires_at": "2020-01-01T00:00:00+00:00"},
        {"id": 6, "kind": "raw", "command": "echo FLUTE-DELAY-OK", "delay": 3},
        {"id": 7, "kind": "action", "action": "economy.deposit", "args": {"amount": "12.50"}, "player": PLAYER},
        {"id": 8, "kind": "action", "action": "message.player", "args": {"text": "hi"}, "player": PLAYER, "require_online": True},
        {"id": 9, "kind": "action", "action": "comms.mute", "args": {"duration": 60}, "player": PLAYER},
    ])
    st = wait("first acks", lambda s: len(acks(s)) >= 8)
    call("/test/queue", [{"id": 1, "kind": "raw", "command": "echo FLUTE-RAW-OK"}])
    st = wait("the NPC in the player list", player_online, 60)
    call("/test/queue", [
        {"id": 10, "kind": "action", "action": "message.player", "args": {"text": "Ваш VIP готов"}, "player": PLAYER, "require_online": True},
        {"id": 11, "kind": "action", "action": "samp.test.gold", "args": {"gold": 100}, "player": PLAYER},
        {"id": 12, "kind": "action", "action": "group.add", "args": {"group": "vip"}, "player": PLAYER},
        {"id": 13, "kind": "action", "action": "comms.gag", "args": {"duration": 600, "ref": "site-gag-1"}, "player": PLAYER},
        {"id": 14, "kind": "action", "action": "notify.player", "args": {"title": "Магазин", "text": "VIP"}, "player": PLAYER},
    ])
    st = wait("player commands and the scripted steps", lambda s: 11 in {a["id"] for a in s["acks"] if a["status"] == "done"}
              and "GM-STEPS-DONE" in log(), 90)
    call("/test/queue", [
        {"id": 15, "kind": "action", "action": "ban.apply", "args": {"duration": 0, "reason": "Читы", "ref": "site-ban-1"}, "player": PLAYER},
    ])
    st = wait("the ban", lambda s: any(e["type"] == "player.quit" for e in s["events"]), 30)
    time.sleep(3)
    resilience = check_resilience()
    st = call("/test/state")
    text = log()

    a = acks(st)
    last = lambda i: (a.get(i) or [{}])[-1]
    syncs = st["syncs"]
    platform = (syncs[-1] if syncs else {}).get("platform", {})
    caps = platform.get("capabilities", {})
    events = st["events"]
    types = [e["type"] for e in events]
    custom = next((e for e in events if e["type"] == "test.custom"), {})
    ban_event = next((e for e in events if e["type"] == "ban.issued"), {})
    gag_event = next((e for e in events if e["type"] == "comms.issued"), {})
    stats = [e for e in events if e["type"] == "player.stats" and e.get("identity") == IDENT]
    counters = {}
    for e in stats:
        for word, n in e["data"]["counters"].items():
            counters[word] = counters.get(word, 0) + n
    quit_at = next((i for i, e in enumerate(events) if e["type"] == "player.quit"), len(events))
    menu_actions = st["menu_actions"]
    paths = [r["path"] for r in st["requests"]]
    with open(INI, encoding="ascii", errors="replace") as f:
        ini = f.read()

    checks = [
        ("syncs arrive", len(syncs) >= 3, len(syncs)),
        ("platform.game = samp", platform.get("game") == "samp", platform.get("game")),
        ("platform.software is open.mp", str(platform.get("software", "")).startswith("open.mp "), platform.get("software")),
        ("platform.plugin", str(platform.get("plugin", "")).startswith("FluteSampConnect/"), platform.get("plugin")),
        ("auth_mode offline, login integration on", platform.get("auth_mode") == "offline" and platform.get("login_integration") is True, platform),
        ("actions: raw, native and declared", {"raw", "player.kick", "ban.apply", "economy.deposit", "samp.test.gold"} <= set(caps.get("actions", [])), caps.get("actions")),
        ("comms.mute not offered", "comms.mute" not in caps.get("actions", []), caps.get("actions")),
        ("menu renderer", (caps.get("menu") or {}).get("max_items_per_page") == 15, caps.get("menu")),
        ("every request signed, none refused", st["signed_requests"] == len(st["requests"]) and st["bad_signatures"] == 0, (st["signed_requests"], len(st["requests"]), st["bad_signatures"])),
        ("every request asks for a signed answer", all(r["nonce"] for r in st["requests"]), None),
        ("token never on the wire: key id on every request", st["bearer_requests"] == 0 and st["keyed_requests"] == len(st["requests"]), (st["bearer_requests"], st["keyed_requests"], len(st["requests"]))),
        ("flute_setup refused while an RCON admin is in the game", "flute_setup refused" in text and "evil.example" not in ini, None),
        ("bodies are pure ASCII", not any(r["non_ascii"] for r in st["requests"]), None),
        ("sub-directory prefix", all(p.startswith("/sub/api/v1/link/") for p in paths), paths[:3]),
        ("ini rewritten by flute_setup", f"url = {MOCK}/sub" in ini and "language = ru" in ini, None),
        ("raw ran once", text.count("FLUTE-RAW-OK") == 1 and last(1).get("status") == "done" and last(1).get("claim_token"), (text.count("FLUTE-RAW-OK"), a.get(1))),
        ("re-delivered id acked done again", len(a.get(1, [])) >= 2 and all(x["status"] == "done" for x in a.get(1, [])), a.get(1)),
        ("broadcast done", last(2).get("status") == "done", a.get(2)),
        ("unknown action: unsupported_action", last(3).get("reason") == "unsupported_action", a.get(3)),
        ("blacklisted raw refused, server alive", last(4).get("reason") == "invalid_args", a.get(4)),
        ("expired not run", last(5).get("reason") == "expired" and "FLUTE-EXPIRED" not in text, a.get(5)),
        ("delay honoured", last(6).get("status") == "done" and "FLUTE-DELAY-OK" in text, a.get(6)),
        ("gamemode action for an offline player", last(7).get("status") == "done" and "GM-DEPOSIT cents=1250" in text and "economy.deposit player=65535" in text, a.get(7)),
        ("require_online for an offline player deferred", last(8).get("status") == "deferred" and last(8).get("reason") == "player_offline", a.get(8)),
        ("comms.mute unsupported without a voice integration", last(9).get("reason") == "unsupported_action", a.get(9)),
        ("player reported after login", player_online(st), None),
        ("player.join for the identity", any(e["type"] == "player.join" and e.get("identity") == IDENT for e in events), None),
        ("events carry ids", all(e.get("id") for e in events), None),
        ("message.player online done", last(10).get("status") == "done", a.get(10)),
        ("pending gamemode action completed later", last(11).get("status") == "done" and "GM-GOLD-COMPLETE 11 -> 1" in text, a.get(11)),
        ("failure reason from the gamemode", last(12).get("status") == "failed" and last(12).get("reason") == "no_such_group", a.get(12)),
        ("custom event, Cyrillic decoded", custom.get("data", {}).get("x") == "привет" and custom.get("identity") == IDENT, custom),
        ("ban.issued from the gamemode", ban_event.get("data", {}).get("source") == "testadmin" and ban_event["data"].get("duration") == 600 and "ref" not in ban_event["data"], ban_event),
        ("gag echo carries the site's ref", gag_event.get("data", {}).get("ref") == "site-gag-1" and gag_event["data"].get("type") == "gag", gag_event),
        ("notify done", last(14).get("status") == "done", a.get(14)),
        ("/link sent the code", any(l.get("code") == "PENDCODE" and l.get("identity") == IDENT for l in st["links"]), st["links"]),
        ("/sitebalance path", any(p.startswith("/sub/api/v1/link/players/samp:main:test_player%5B1%5D") for p in paths), None),
        ("menu fetched with identity and locale", any("/menu?identity=samp%3Amain%3Atest_player%5B1%5D&locale=ru" in p for p in paths), None),
        ("disabled button posts nothing", not any(m.get("item_id") == "shop.sold_out" for m in menu_actions), None),
        ("menu confirm then purchase", any(m.get("item_id") == "shop.vip30" and m.get("payload", {}).get("confirmed") is True and len(m["payload"].get("request_id", "")) == 16 for m in menu_actions), menu_actions),
        ("second menu page reached", any(m.get("item_id") == "shop.item13" for m in menu_actions), [m.get("item_id") for m in menu_actions]),
        ("settings toggle posts the new value", any(m.get("item_id") == "settings.notify" and m.get("payload", {}).get("value") is True for m in menu_actions), menu_actions),
        ("death event", "player.death" in types, types),
        ("player.stats deltas add up", counters == {"shots": 2, "hits": 1, "damage": 46, "suicides": 1}, [e["data"] for e in stats]),
        ("player.stats: distinct ids, last one before player.quit", len({e.get("id") for e in stats}) == len(stats)
         and stats and events.index(stats[-1]) < quit_at, [e.get("id") for e in stats]),
        ("site ban kicks the player", last(15).get("status") == "done" and any(e["type"] == "player.quit" for e in events), a.get(15)),
        *resilience,
        ("no script errors", "Run time error" not in text and "AMX backtrace" not in text, None),
    ]
    ok = True
    for name, passed, detail in checks:
        print(f"[{'PASS' if passed else 'FAIL'}] {name}" + ("" if passed or detail is None else f" -- {detail}"), flush=True)
        ok = ok and passed
    if not ok:
        sys.exit(1)
    print(f"FLUTE-INTEGRATION-PASS {len(checks)}", flush=True)


if __name__ == "__main__":
    main()
