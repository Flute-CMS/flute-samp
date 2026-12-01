#!/usr/bin/env bash
# Runs a command in a 32-bit Debian 12 image (the glibc pawn-requests 0.11.1 needs) with the repository at /src
# and this folder as the working directory: how the Linux-only toolchain is used on macOS, Windows and in CI.
#   tools/docker.sh bash tools/test.sh
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BASE=debian:12-slim@sha256:139eacf457e4a322903c5ac9d5ac33da2b12bd1340e830124694a467a415a0d9 # linux/386
IMAGE=flute-samp-tools:5
# Newer Docker's default seccomp profile refuses 32-bit socket calls (DNS, HTTP, the server's own ports), and
# docker build cannot lift it, so the image is made with run + commit and every run is unconfined.
OPTS=(--platform linux/386 --security-opt seccomp=unconfined)
if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
  name="flute-samp-tools-build-$$"
  docker run "${OPTS[@]}" --name "$name" "$BASE" sh -c 'apt-get update -qq && apt-get install -y -qq --no-install-recommends python3 ca-certificates curl unzip libatomic1 openssl >/dev/null && rm -rf /var/lib/apt/lists/*' >&2
  docker commit --change 'WORKDIR /src' "$name" "$IMAGE" >/dev/null
  docker rm "$name" >/dev/null
fi
exec docker run --rm "${OPTS[@]}" -v "$ROOT/..":/src -w "/src/$(basename "$ROOT")" "$IMAGE" "$@"
