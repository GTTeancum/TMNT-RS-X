#!/usr/bin/env bash
# Standalone NXDK fixture viewer. The privately generated MVF1 sidecar is
# deliberately neither built nor embedded here. Use --pad for A-edge cycling.
set -euo pipefail
umask 077
: "${NXDK_DIR:?Set NXDK_DIR to a prepared pinned nxdk checkout}"
export NXDK_DIR
PATH="$NXDK_DIR/bin:$PATH"
if [[ $# -gt 1 || ( $# -eq 1 && "$1" != --pad ) ]]; then
    printf '%s\n' 'Usage: bash build_xbox_viewer.sh [--pad]' >&2
    exit 2
fi
src="$(cd -- "$(dirname -- "$0")" && pwd)"
pin=848bc0e9b4cfbc07905b95acd63d7a08f82f89dc
[[ "$(git -C "$NXDK_DIR" rev-parse HEAD)" == "$pin" ]] || {
    printf '%s\n' 'Wrong nxdk revision; no build attempted.' >&2
    exit 1
}
work="$(mktemp -d /tmp/marvel-xbox-viewer.XXXXXX)"
printf 'Private build directory: %s\n' "$work"
lib="$NXDK_DIR/lib"
flags=(-std=c99 -ffunction-sections -fdata-sections -Wall -Wextra -Werror -Wno-unused-command-line-argument)
libs=("$lib/xboxkrnl/libxboxkrnl.lib" "$lib/libnxdk_automount_d.lib")
title='Marvel Sprite Viewer'
if [[ $# -eq 1 ]]; then
    flags+=(-I "$lib/sdl/SDL2/include" -DXBOX -DMVF_PAD)
    libs+=("$lib/libSDL2.lib")
    title='Marvel Sprite Pad Viewer'
fi
for name in libpdclib winmm libwinapi libnxdk_hal libnxdk libpbkit nxdk_usb libxboxrt; do
    libs+=("$lib/$name.lib")
done
nxdk-cc "${flags[@]}" -c "$src/nxdk_sprite_viewer.c" -o "$work/viewer.obj"
nxdk-link -stack:524288 -include:_automount_d_drive -map:"$work/main.map" \
    -out:"$work/main.exe" "$work/viewer.obj" "${libs[@]}"
"$NXDK_DIR/tools/cxbe/cxbe" -OUT:"$work/default.xbe" "-TITLE:$title" "$work/main.exe"
python3 - "$work" "$#" <<'PY'
from pathlib import Path
import hashlib
import struct
import sys

base = Path(sys.argv[1])
pe = (base / "main.exe").read_bytes()
pe_at = struct.unpack_from("<I", pe, 0x3c)[0]
xbe = (base / "default.xbe").read_bytes()
symbols = (base / "main.map").read_text()
if pe[pe_at:pe_at + 6] != b"PE\0\0\x4c\x01" or xbe[:4] != b"XBEH":
    raise SystemExit("Unexpected binary format")
if "automount_d_drive" not in symbols:
    raise SystemExit("D: mount constructor did not link")
if sys.argv[2] == "1" and "SDL_GameControllerGetButton" not in symbols:
    raise SystemExit("Controller poll did not link")
print(f"Built {len(xbe)} bytes; SHA-256 {hashlib.sha256(xbe).hexdigest()}. Not boot-tested.")
print("Stage your private sidecar at marvel/frames.mvf beside default.xbe.")
PY
