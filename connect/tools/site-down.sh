#!/usr/bin/env bash
# The site is unreachable: the server must stay up, log the failure and keep retrying.
# Linux x86 (tools/docker.sh elsewhere).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
S="$ROOT/.tmp/server"
"$ROOT/tools/build.sh"
mkdir -p "$S/scriptfiles"
rm -f "$S"/scriptfiles/flute_link.*
echo "allow_http = 1" >"$S/scriptfiles/flute_link.ini"
code=0
FLUTE_TEST_URL="http://127.0.0.1:18099/sub" "$ROOT/tools/server.sh" "$ROOT/build/integration_gm.amx" "$ROOT/build/flute_link.amx" 20 >"$S/stdout.txt" 2>&1 || code=$?
# Alive at the time limit, and the failure logged at least twice: the sync is retried, not dropped.
if [[ $code -eq 124 ]] && [[ "$(grep -c "Sync failed: network" "$S/log.txt")" -ge 2 ]]; then
  echo "FLUTE-SITE-DOWN-PASS"
  exit 0
fi
echo "Server exit code $code (124 = still running at the time limit):"
grep -vE "component|Loading|Successfully" "$S/stdout.txt" | tail -15
exit 1
