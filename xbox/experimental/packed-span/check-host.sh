#!/usr/bin/env bash
set -euo pipefail
here=$(realpath "$(dirname "$0")")
root=$(realpath "${1:-$here/../../..}")
tmp=$(mktemp -d)
trap 'rm -f "$tmp/packed-span-test"; rmdir "$tmp"' EXIT
args=(-std=gnu11 -O1 -Wall -Wextra -Werror)
if [[ "${TMNX_SANITIZE:-0}" == 1 ]]; then
    args+=(-fsanitize=address,undefined -fno-omit-frame-pointer -g)
fi
"${CC:-cc}" "${args[@]}" -I"$root/xbox/render" -I"$here" "$here/test-packed-span.c" -o "$tmp/packed-span-test"
"$tmp/packed-span-test"
