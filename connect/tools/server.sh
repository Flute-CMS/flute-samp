#!/usr/bin/env bash
# Stages a headless open.mp server in .tmp/server and runs it until the script asks it to exit (or the timeout).
#   tools/server.sh <gamemode.amx> [filterscript.amx] [timeout-seconds]
# Linux x86 only (tools/docker.sh on other systems). Output goes to stdout and .tmp/server/log.txt.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
T="$ROOT/.tmp/tools"
S="$ROOT/.tmp/server"
GM="$1"; FS="${2:-}"; LIMIT="${3:-120}"
[[ -x "$S/omp-server" ]] || { mkdir -p "$S"; cp -r "$T/omp/." "$S/"; }
mkdir -p "$S/plugins" "$S/gamemodes" "$S/filterscripts" "$S/scriptfiles"
cp "$T/requests/plugins/requests.so" "$S/plugins/"
cp "$GM" "$S/gamemodes/"
side='[]'
if [[ -n "$FS" ]]; then cp "$FS" "$S/filterscripts/"; side="[\"filterscripts/$(basename "$FS" .amx)\"]"; fi
cat >"$S/config.json" <<JSON
{
  "announce": false, "enable_query": false, "website": "${FLUTE_TEST_URL:-}", "max_players": 20, "max_bots": 5, "name": "Flute test",
  "logging": {"enable": true, "file": "log.txt", "use_timestamp": false},
  "network": {"port": ${OMP_PORT:-7777}, "bind": "127.0.0.1"},
  "rcon": {"enable": false},
  "pawn": {"legacy_plugins": ["requests"], "main_scripts": ["$(basename "$GM" .amx) 1"], "side_scripts": $side}
}
JSON
cd "$S"
rm -f log.txt
timeout "$LIMIT" ./omp-server || code=$?
exit "${code:-0}"
