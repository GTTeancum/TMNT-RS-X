#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
: "${NXDK_DIR:?Set NXDK_DIR to the pinned checkout.}"
here=$(cd "$(dirname "$0")" && pwd)
sdl="$NXDK_DIR/lib/sdl/SDL2"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
for mode in sdk native32; do
  opts=()
  if [[ $mode == native32 ]]; then opts+=(-DHAVE_GCC_ATOMICS=1); fi
  "${CC:-cc}" -std=gnu11 -O2 -pthread -I"$sdl/include" -I"$sdl/src" "${opts[@]}" "$sdl/src/atomic/SDL_atomic.c" "$here/test-atomic.c" -o "$tmp/$mode"
  "$tmp/$mode"
done
