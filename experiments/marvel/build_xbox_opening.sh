#!/usr/bin/env bash
# Standalone diagnostic encounter build. Owner files only in private stage.
set -euo pipefail
umask 077
: "${NXDK_DIR:?Set NXDK_DIR to a prepared pinned nxdk checkout}"
if (( $# < 2 || $# > 4 )); then
  printf '%s\n' 'Usage: build_xbox_opening.sh OWNED.7z PRIVATE_AUTHORED.json [--continuation|--guard-demo|--full-block] [--wide-terrain]' >&2
  exit 2
fi
archive=$1; authored=$2; shift 2
mode=()
width=()
for flag; do
    case "$flag" in
        --continuation|--guard-demo|--full-block) mode+=("$flag");;
        --wide-terrain) width=("$flag");;
        *) printf 'Unknown mode: %s\n' "$flag" >&2; exit 2;;
    esac
done
export NXDK_DIR
PATH="$NXDK_DIR/bin:$PATH"
pin=848bc0e9b4cfbc07905b95acd63d7a08f82f89dc
[[ "$(git -C "$NXDK_DIR" rev-parse HEAD)" == "$pin" ]] || {
    printf '%s\n' 'Wrong NXDK revision.' >&2
    exit 1
}
src="$(cd -- "$(dirname -- "$0")" && pwd)"
work="$(mktemp -d /tmp/marvel-xbox-opening-render.XXXXXX)"
stage="$work/stage"
mkdir -p "$stage/marvel"
printf 'Private build directory: %s\n' "$work"
# Private collision bytes stage externally; include only authored config metadata.
python3 -B "$src/pack_opening_live.py" stage-config "$archive" "$authored" "${mode[@]}" "${width[@]}" --stage-dir "$work"
mv -- "$work/opening.mvq" "$stage/marvel/opening.mvq"
python3 -B "$src/pack_opening_live.py" art "$archive" "$authored" "${mode[@]}" > "$stage/marvel/opening.moa"

flags=(-I"$work" -I"$src" -I"$NXDK_DIR/lib/sdl/SDL2/include" -DXBOX -std=c11
       -ffunction-sections -fdata-sections -fno-fast-math -Wall -Wextra -Werror -Wno-unused-command-line-argument)
objs=()
for name in opening_xbox opening_runtime opening_terrain wall_bug_spawn bug_ko bug_block late_bug_spawn; do
    nxdk-cc "${flags[@]}" -c "$src/$name.c" -o "$work/$name.obj"
    objs+=("$work/$name.obj")
done
lib="$NXDK_DIR/lib"
libs=("$lib/xboxkrnl/libxboxkrnl.lib" "$lib/libnxdk_automount_d.lib" "$lib/libSDL2.lib")
for name in libpdclib winmm libwinapi libnxdk_hal libnxdk libpbkit nxdk_usb libxboxrt; do
    libs+=("$lib/$name.lib")
done
nxdk-link -stack:524288 -include:_automount_d_drive -map:"$work/main.map" \
    -out:"$work/main.exe" "${objs[@]}" "${libs[@]}"
"$NXDK_DIR/tools/cxbe/cxbe" -OUT:"$stage/default.xbe" "-TITLE:Marvel Opening Combat" "$work/main.exe"
python3 -B - "$work" <<'VERIFY'
from pathlib import Path
import hashlib
import struct
import sys

d=Path(sys.argv[1]); stage=d/"stage"
pe=(d/"main.exe").read_bytes()
p=struct.unpack_from("<I",pe,0x3c)[0]
xbe=(stage/"default.xbe").read_bytes()
if pe[p:p+6]!=b"PE\0\0\x4c\x01" or xbe[:4]!=b"XBEH":
    raise SystemExit("not an i386 native XBE")
symbols=(d/"main.map").read_text(errors="replace")
for s in ("automount_d_drive","opening_runtime_tick","SDL_GameControllerGetButton",
          "SDL_GameControllerGetAxis","XVideoGetFB","XVideoFlushFB"):
    if s not in symbols: raise SystemExit(f"missing linked {s}")
q=(stage/"marvel/opening.mvq").read_bytes()
if q in xbe or q in pe: raise SystemExit("owned collision bytes accidentally embedded")
print(f"Linked private XBE ({len(xbe)} B, {hashlib.sha256(xbe).hexdigest()}); no boot test.")
print(f"Private {q[:4].decode()} sidecar: {len(q)} bytes, external to PE/XBE.")
VERIFY
