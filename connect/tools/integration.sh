#!/usr/bin/env bash
# End to end: open.mp server + pawn-requests + flute_link.amx + tests/integration_gm.amx against the site mock.
#   tools/integration.sh          over HTTP
#   TLS=1 tools/integration.sh    over HTTPS with a throwaway CA added to the system trust store (in a container)
# Linux x86 (tools/docker.sh elsewhere). Everything runs inside this one process tree and is stopped at the end.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
S="$ROOT/.tmp/server"
"$ROOT/tools/build.sh"
mkdir -p "$S/scriptfiles"
rm -f "$S"/scriptfiles/flute_link.*
cat >"$S/scriptfiles/flute_link.ini" <<'INI'
url =
token =
allow_raw = 1
language = ru
INI
MOCK_ARGS=(--port 18080 --prefix /sub)
SCHEME=http
if [[ "${TLS:-0}" != 1 ]]; then
  echo "allow_http = 1" >>"$S/scriptfiles/flute_link.ini"
fi
if [[ "${TLS:-0}" == 1 ]]; then
  K="$ROOT/.tmp/tls"
  rm -rf "$K" && mkdir -p "$K"
  openssl req -x509 -newkey rsa:2048 -nodes -days 1 -subj "/CN=Flute test CA" -keyout "$K/ca.key" -out "$K/ca.crt" 2>/dev/null
  openssl req -newkey rsa:2048 -nodes -subj "/CN=127.0.0.1" -keyout "$K/site.key" -out "$K/site.csr" 2>/dev/null
  printf 'subjectAltName=IP:127.0.0.1\n' >"$K/ext.cnf"
  openssl x509 -req -in "$K/site.csr" -CA "$K/ca.crt" -CAkey "$K/ca.key" -CAcreateserial -days 1 -extfile "$K/ext.cnf" -out "$K/site.crt" 2>/dev/null
  cp "$K/ca.crt" /usr/local/share/ca-certificates/flute-test.crt
  update-ca-certificates >/dev/null
  MOCK_ARGS+=(--tls-cert "$K/site.crt" --tls-key "$K/site.key")
  SCHEME=https
fi
python3 "$ROOT/tools/mock_flute.py" "${MOCK_ARGS[@]}" &
MOCK=$!
FLUTE_TEST_URL="$SCHEME://127.0.0.1:18080/sub" "$ROOT/tools/server.sh" "$ROOT/build/integration_gm.amx" "$ROOT/build/flute_link.amx" 240 >"$S/stdout.txt" 2>&1 &
SERVER=$!
trap 'kill $SERVER $MOCK 2>/dev/null || true; pkill -f omp-server 2>/dev/null || true' EXIT
sleep 1
code=0
python3 "$ROOT/tests/verify_integration.py" "$SCHEME://127.0.0.1:18080" "$S/log.txt" "$S/scriptfiles/flute_link.ini" 240 || code=$?
if [[ $code -ne 0 ]]; then
  grep -E "Flute|GM-|error|Error" "$S/log.txt" | tail -60 || true
fi
exit $code
