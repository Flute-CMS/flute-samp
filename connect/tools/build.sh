#!/usr/bin/env bash
# Compiles the filterscript and the test scripts into build/. Linux x86 (tools/docker.sh elsewhere).
#   tools/build.sh            against the SA-MP includes (the release build, loads on SA-MP and open.mp)
#   STDLIB=omp tools/build.sh against the open.mp includes (catches what open.mp deprecates)
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
T="$ROOT/.tmp/tools"
"$ROOT/tools/fetch-tools.sh" >/dev/null
mkdir -p "$ROOT/build"
if [[ "${STDLIB:-samp}" == omp ]]; then
  STD=(-i"$T/omp/qawno/include")
else
  STD=(-i"$T/samp-stdlib" -i"$T/pawn-stdlib")
fi
INC=(-i"$ROOT/src" -i"$ROOT/include" "${STD[@]}" -i"$T/requests/includes")
pawncc() { LD_LIBRARY_PATH="$T/pawnc/lib" "$T/pawnc/bin/pawncc" "$@" -d1 -O1 '-;+' '-(+' -Z+ -w239; }
for src in "$ROOT"/filterscripts/*.pwn "$ROOT"/tests/*.pwn; do
  [[ -e "$src" ]] || continue
  out="$ROOT/build/$(basename "$src" .pwn).amx"
  log="$(pawncc "$src" "${INC[@]}" -o"$out" 2>&1)" || { echo "$log"; exit 1; }
  if grep -qE "warning|error" <<<"$log"; then echo "$log"; exit 1; fi
done
echo "Build OK (${STDLIB:-samp} includes)"
