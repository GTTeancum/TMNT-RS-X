#!/usr/bin/env bash
set -euo pipefail
here="$(realpath "$(dirname "$0")")"
root="$(realpath "${1:-$here/../../..}")"
tmp="$(mktemp -d)"
trap 'rm -f "$tmp/test-rowplan"; rmdir "$tmp"' EXIT
flags=(-std=c11 -O2 -Wall -Wextra -Werror -Wno-unused-function)
if [[ "${TMNX_SANITIZE:-0}" == 1 ]]; then
    flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -g)
fi
"${CC:-cc}" "${flags[@]}" -I"$root/xbox/render" \
    -I"$root/xbox/experimental/packed-span" -I"$here" \
    "$here/test-rowplan.c" -o "$tmp/test-rowplan"
"$tmp/test-rowplan"
