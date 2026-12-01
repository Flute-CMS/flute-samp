#!/usr/bin/env bash
# Downloads the toolchain into .tmp/tools: pawncc, the SA-MP and Pawn standard includes, pawn-requests and the
# open.mp server. Everything is pinned by version and SHA-256; a second run reuses what is there. Linux x86 binaries only: on another OS
# run the tools inside tools/docker.sh.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
T="$ROOT/.tmp/tools"
PAWNCC_VERSION=3.10.11
OMP_VERSION=v1.6.7.3218
REQUESTS_VERSION=v0.11.1
REQUESTS_COMMIT=10ee30cb7952193e56e954b68880317e9e27bd63 # the v0.11.1 tag
SAMP_STDLIB=8ffb055624308b25521665b60e78b5e6e6b3717f
PAWN_STDLIB=e96507d9a6ddaae5bb0f3ec31479ba805aeff964
mkdir -p "$T"

fetch() { # url sha256 dest-dir [tar-strip]
  local url="$1" sha="$2" dest="$3" tmp
  [[ -e "$dest/.done" ]] && return 0
  rm -rf "$dest" && mkdir -p "$dest"
  tmp="$(mktemp "$T/dl.XXXXXX")"
  curl -fsSL "$url" -o "$tmp"
  if [[ "$(sha256sum "$tmp" | cut -d' ' -f1)" != "$sha" ]]; then
    echo "SHA-256 mismatch for $url" >&2
    rm -f "$tmp"
    exit 1
  fi
  case "$url" in
    *.zip) unzip -oq "$tmp" -d "$dest" ;;
    */LICENSE) cp "$tmp" "$dest/LICENSE" ;;
    *) tar -xzf "$tmp" -C "$dest" --strip-components="${4:-0}" ;;
  esac
  rm -f "$tmp"
  touch "$dest/.done"
}

fetch "https://github.com/openmultiplayer/compiler/releases/download/v$PAWNCC_VERSION/pawnc-$PAWNCC_VERSION-linux.tar.gz" \
  13977433acb1dfb23e3ec6354f622115d5073e97aced9395058a9db59d2564c2 "$T/pawnc" 1
fetch "https://codeload.github.com/pawn-lang/samp-stdlib/tar.gz/$SAMP_STDLIB" \
  4bac878fa0f750279c96ba5be9760b951c3493537cea21d83ee75d0254124c4a "$T/samp-stdlib" 1
fetch "https://codeload.github.com/pawn-lang/pawn-stdlib/tar.gz/$PAWN_STDLIB" \
  a3d840b1f34491d2c0ac843a22f168e170821b1ddfc720b493317e6cb0d1c768 "$T/pawn-stdlib" 1
fetch "https://github.com/Southclaws/pawn-requests/releases/download/$REQUESTS_VERSION/pawn-requests-linux.zip" \
  2d5d71247bfc4f7f5c7dd5d7d35018c9cff0fb9553b2a13afa94b70d9c9985be "$T/requests"
fetch "https://raw.githubusercontent.com/Southclaws/pawn-requests/$REQUESTS_COMMIT/LICENSE" \
  5006ba7a342e8b47bdfc4727b2eec33831bf68b531480530e3c78db5549f8cc6 "$T/requests-license"
fetch "https://github.com/openmultiplayer/open.mp/releases/download/$OMP_VERSION/open.mp-linux-x86.tar.gz" \
  0f7bfe70bb68ea780fe24a910b69412046e53d10feb65a9d4a9de8ff1f7f1329 "$T/omp" 1

# Exported static libstdc++ in requests.so binds to omp-server's copy and aborts the server on the first failed
# request: tools/patch-requests.py. tools/package.sh ships the patched file.
REQ_SO="$T/requests/plugins/requests.so"
if [[ "$(sha256sum "$REQ_SO" | cut -d' ' -f1)" == 5fe03c8ed6d151839adceb51398752d99b7ee1aa762ad1d50f16d1a939037751 ]]; then
  python3 "$ROOT/tools/patch-requests.py" "$REQ_SO"
fi
if [[ "$(sha256sum "$REQ_SO" | cut -d' ' -f1)" != 4101884e11546079b93d6fe7f851d76b1d772fd4b32ab7c833ca7b66d02bdba1 ]]; then
  echo "Unexpected SHA-256 of $REQ_SO" >&2
  exit 1
fi
echo "$T"
