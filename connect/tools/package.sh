#!/usr/bin/env bash
# Builds dist/FluteSampConnect-<version>.zip: the compiled filterscript, the gamemode include, the sources, the
# READMEs and the Linux requests.so that survives a failed request (tools/fetch-tools.sh).
# tools/package.sh [version]; a given version must match FLUTE_VERSION in src/flute/globals.inc.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION="$(sed -n 's/^#define FLUTE_VERSION "\(.*\)"$/\1/p' "$ROOT/src/flute/globals.inc")"
if [[ -n "${1:-}" && "$1" != "$VERSION" ]]; then
  echo "Version $1 does not match FLUTE_VERSION $VERSION in src/flute/globals.inc" >&2
  exit 1
fi
"$ROOT/tools/build.sh"
STAGE="$ROOT/.tmp/package/FluteSampConnect-$VERSION"
rm -rf "$ROOT/.tmp/package" && mkdir -p "$STAGE/filterscripts" "$STAGE/include" "$STAGE/plugins" "$ROOT/dist"
cp "$ROOT/build/flute_link.amx" "$ROOT/filterscripts/flute_link.pwn" "$STAGE/filterscripts/"
cp "$ROOT/include/flute_link.inc" "$STAGE/include/"
cp "$ROOT/.tmp/tools/requests/plugins/requests.so" "$STAGE/plugins/"
cp "$ROOT/.tmp/tools/requests-license/LICENSE" "$STAGE/plugins/requests-LICENSE.txt"
cp -r "$ROOT/src" "$STAGE/src"
cp "$ROOT/../docs/connect/README.md" "$ROOT/../docs/connect/README.ru.md" "$ROOT/../LICENSE" "$STAGE/"
OUT="$ROOT/dist/FluteSampConnect-$VERSION.zip"
rm -f "$OUT"
(cd "$STAGE" && python3 -c 'import os, sys, zipfile
with zipfile.ZipFile(sys.argv[1], "w", zipfile.ZIP_DEFLATED) as z:
    for d, _, fs in os.walk("."):
        for f in sorted(fs):
            p = os.path.join(d, f)[2:]
            z.write(p, p)' "$OUT")
echo "$OUT"
