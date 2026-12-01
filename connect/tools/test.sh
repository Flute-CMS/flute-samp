#!/usr/bin/env bash
# Builds everything and runs the pure tests in a headless open.mp server. Linux x86 (tools/docker.sh elsewhere).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
"$ROOT/tools/build.sh"
out="$("$ROOT/tools/server.sh" "$ROOT/build/pure_test.amx" "" 120 2>&1 || true)"
grep -E "FAIL|FLUTE-TESTS" <<<"$out" || true
grep -q "FLUTE-TESTS-PASS" <<<"$out"
