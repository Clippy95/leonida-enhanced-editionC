#!/usr/bin/env bash
# Build leonida-ee.elf from this checkout in the build container (Docker), the same way the release workflow does.
#
#   build/build.sh            image (first run, or after build/Dockerfile changed: a few minutes), then
#                             `make -C src clean all` inside it
#   build/build.sh TEST=route a test build (src/Makefile says which there are); without a word it is always the normal one
#
# The image is tagged with a hash of build/Dockerfile, so a changed Dockerfile always gets a fresh image instead of
# a stale toolchain. LEONIDA_IMAGE=<image> uses that image instead; LEONIDA_CONTAINER=<name> names the container
# (default: one name per run, so two checkouts can build at the same time).
#
# The checkout is mounted at /src: paths that end up in the radio player (its DT_RUNPATH) are the same on every
# machine. Output: src/leonida-ee.elf; the toolchain versions, the SHA-256 and the embedded radio ELFs' fnv1a32 are
# printed at the end.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
host() { if command -v cygpath >/dev/null 2>&1; then cygpath -w "$1"; else printf '%s' "$1"; fi; }
export MSYS_NO_PATHCONV=1

# Optional QSSR build, with both local inputs outside the checkout.
# QSSR_GAME_ELF=/path/to/eboot.elf QSSR_PRX=/path/to/libScePsmlMfsr2b.prx build/build.sh QSSR=1
# At runtime supply the verified module separately at /data/leonida-ee/qssr/libScePsmlMfsr2b.prx.
qssr_mounts=()
if [[ " $* " == *" QSSR=1 "* ]]; then
  if [[ ! -f "${QSSR_GAME_ELF:-}" || ! -f "${QSSR_PRX:-}" ]]; then
    echo 'Set QSSR_GAME_ELF and QSSR_PRX to the two local input files.' >&2
    exit 1
  fi
  qssr_mounts=(-v "$(host "$QSSR_GAME_ELF"):/qssr/game.elf:ro" -v "$(host "$QSSR_PRX"):/qssr/module.prx:ro"
               -e QSSR_GAME_ELF=/qssr/game.elf -e QSSR_PRX=/qssr/module.prx)
fi
DF_HASH="$(sha256sum "$ROOT/build/Dockerfile" | cut -c1-12)"
IMAGE="${LEONIDA_IMAGE:-leonida-ee-build:df-$DF_HASH}"
NAME="${LEONIDA_CONTAINER:-leonida-ee-build-$$}"
if [ -z "${LEONIDA_IMAGE:-}" ] && ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
  docker build -t "$IMAGE" "$(host "$ROOT/build")"
fi
docker run --rm --name "$NAME" -v "$(host "$ROOT"):/src" -w /src/src "${qssr_mounts[@]}" "$IMAGE" \
  bash -euo pipefail -c 'dpkg-query -W clang-18 lld-18 gcc nasm cmake 2>/dev/null || true
    make clean >/dev/null && make "$@" && sha256sum leonida-ee.elf && ls -l leonida-ee.elf' build "$@"
