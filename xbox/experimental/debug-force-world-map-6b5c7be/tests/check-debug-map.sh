#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
src=$(cd "${1:?usage: bash check-debug-map.sh <patched checkout>}" && pwd)
out=$(mktemp -d)
trap 'rm -rf -- "$out"' EXIT
make -C "$src/xbox" DEBUG_WORLD_MAP=1 BUILD="$out/debug" stage
s="$out/debug/stage"
cc=${CC:-cc}
flags=(-std=gnu11 -O1 -g -ffunction-sections -fdata-sections -fno-pie -DTMNX_XBOX -DTMNX_DEBUG_WORLD_MAP -D__3DS__
       -fsanitize=address,undefined -fno-omit-frame-pointer -Werror=implicit-function-declaration
       -I"$src/xbox/compat" -I"$src/xbox/include" -I"$s/source" -I"$s/include")
"$cc" "${flags[@]}" -c "$s/source/save.c" -o "$out/save.o"
"$cc" "${flags[@]}" -c "$s/source/story.c" -o "$out/story.o"
"$cc" "${flags[@]}" -no-pie -Wl,--gc-sections "$here/test-map-debug.c" "$out/story.o" "$out/save.o" -o "$out/test"
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 "$out/test"
if nm -u "$out/save.o" | grep -E 'f(open|read|write)|rename|remove|tmnxFs|threadCreate'; then exit 1; fi
if nm -u "$out/story.o" | grep -E 'gameRun|frontendSelectHero|worldMapStageSecrets|saveWrite'; then exit 1; fi
echo "PASS: no persistent I/O/writer import or gameplay entry in debug objects"
