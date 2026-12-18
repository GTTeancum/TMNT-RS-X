#!/usr/bin/env bash
# Alternate diagnostic XBE. Does not modify or replace any normal pad artifact.
set -euo pipefail
umask 077
: "${NXDK_DIR:?Set NXDK_DIR to prepared pinned nxdk}"
if (( $# != 1 )); then
  printf '%s\n' 'Usage: build_xbox_tape_probe.sh PRIVATE_FULL_CONFIG_HEADER' >&2
  exit 2
fi
export NXDK_DIR
PATH="$NXDK_DIR/bin:$PATH"
pin=848bc0e9b4cfbc07905b95acd63d7a08f82f89dc
[[ "$(git -C "$NXDK_DIR" rev-parse HEAD)" == "$pin" ]]
src="$(cd -- "$(dirname -- "$0")" && pwd)"
work="$(mktemp -d /tmp/marvel-opening-tape-probe.XXXXXX)"
printf 'Private tape probe build directory: %s\n' "$work"
# Never scan the owner archive, assets, saves, firmware or input tape in a build.
# A separate private, already-validated numeric full configuration is required.
grep -Fxq 'enum { opening_terrain_cols = 80 };' "$1"
if grep -q 'private_terrain\[' "$1"; then
    printf '%s\n' 'Config must not contain an embedded terrain byte array.' >&2
    exit 1
fi
cp -- "$1" "$work/opening_private_config.inc"
flags=(-std=c11 -O2 -fno-fast-math -ffunction-sections -fdata-sections -Wno-unused-command-line-argument
       -Wall -Wextra -Werror -I"$work" -I"$src" -DXBOX)
objects=()
for unit in opening_xbox_tape opening_runtime opening_terrain wall_bug_spawn bug_ko bug_block late_bug_spawn; do
    nxdk-cc "${flags[@]}" -c "$src/$unit.c" -o "$work/$unit.obj"
    objects+=("$work/$unit.obj")
done
lib="$NXDK_DIR/lib"
libs=("$lib/xboxkrnl/libxboxkrnl.lib" "$lib/libnxdk_automount_d.lib")
for name in libpdclib winmm libwinapi libnxdk_hal libnxdk libpbkit nxdk_usb libxboxrt; do
    libs+=("$lib/$name.lib")
done
nxdk-link -stack:524288 -include:_automount_d_drive -map:"$work/main.map" \
    -out:"$work/main.exe" "${objects[@]}" "${libs[@]}"
"$NXDK_DIR/tools/cxbe/cxbe" -OUT:"$work/tape_probe.xbe" '-TITLE:Marvel MOT1 Tape Probe' "$work/main.exe"
python3 -B - "$work" <<'PY'
from pathlib import Path
import hashlib
import struct
import sys

base=Path(sys.argv[1])
p=(base/"main.exe").read_bytes()
off=struct.unpack_from("<I",p,0x3c)[0]
xbe=(base/"tape_probe.xbe").read_bytes()
symbols=(base/"main.map").read_text()
if p[off:off+6]!=b"PE\0\0\x4c\x01" or not xbe.startswith(b"XBEH"):
    raise SystemExit("not native i386 XBE")
for symbol in ("automount_d_drive","opening_runtime_tick","XVideoGetFB","XVideoFlushFB","GetTickCount"):
    if symbol not in symbols:
        raise SystemExit(f"missing linked {symbol}")
for symbol in ("SDL_GameController","opening_tape_write"):
    if symbol in symbols:
        raise SystemExit(f"unexpected alternate-build symbol {symbol}")
print(f"Linked alternate read-only MOT1 XBE ({len(xbe)} B, SHA-256 {hashlib.sha256(xbe).hexdigest()}); not boot-tested.")
PY
