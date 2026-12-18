#!/usr/bin/env bash
# Compile only in private scratch; MOA1 and generated runtime config never enter Git.
set -euo pipefail
umask 077
: "${NXDK_DIR:?Path to the installed SDK for SDL2 headers}"
if (( $# < 2 )); then
  printf '%s\n' 'Usage: run_opening_live.sh OWNED.7z PRIVATE_AUTHORED.json [--auto] [--frames] [--continuation|--guard-demo]' >&2
  exit 2
fi
src=$(cd -- "$(dirname -- "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
archive=$1; authored=$2; shift 2
mode=()
for flag; do
    case "$flag" in
        --continuation|--guard-demo) mode+=("$flag");;
        --auto|--frames) ;;
        *) printf 'Unknown flag: %s\n' "$flag" >&2; exit 2;;
    esac
done
python3 -B "$src/pack_opening_live.py" config "$archive" "$authored" "${mode[@]}" > "$tmp/opening_private_config.inc"
python3 -B "$src/pack_opening_live.py" art "$archive" "$authored" "${mode[@]}" > "$tmp/opening.moa"
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -O2 -I"$src" -I"$tmp" \
  -I"$NXDK_DIR/lib/sdl/SDL2/include" "$src"/{opening_runtime,opening_terrain,wall_bug_spawn,bug_ko,bug_block,late_bug_spawn,opening_live}.c \
  "${SDL2_LIB:-/lib/x86_64-linux-gnu/libSDL2-2.0.so.0}" -lm -o "$tmp/opening-live"
"$tmp/opening-live" "$tmp/opening.moa" "$@"
