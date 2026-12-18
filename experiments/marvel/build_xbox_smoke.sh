#!/usr/bin/env bash
# Build an asset-free, synthetic test XBE, not a playable game.
# Requires a prepared pinned nxdk and Clang/LLD on PATH.
set -euo pipefail
umask 077
: "${NXDK_DIR:?Set NXDK_DIR to a prepared pinned nxdk checkout}"
export NXDK_DIR
case "${1:-}" in
    '') variant=default ;;
    --bug-sequence) variant=bug ;;
    *) printf '%s\n' 'Usage: build_xbox_smoke.sh [--bug-sequence]' >&2; exit 2 ;;
esac
if [ "$#" -gt 1 ]; then exit 2; fi
PATH="$NXDK_DIR/bin:$PATH"
src="$(cd -- "$(dirname -- "$0")" && pwd)"
pin=848bc0e9b4cfbc07905b95acd63d7a08f82f89dc
if [[ "$(git -C "$NXDK_DIR" rev-parse HEAD)" != "$pin" ]]; then
    printf '%s\n' 'Wrong nxdk revision; no build attempted.' >&2
    exit 1
fi
work="$(mktemp -d /tmp/marvel-xbox-smoke.XXXXXX)"
printf 'Private build directory: %s\n' "$work"
flags=(-std=c99 -ffunction-sections -fdata-sections -fno-fast-math -Wall -Wextra -Werror -Wno-unused-command-line-argument)
objs=()
compile_checks() {
while read -r unit macro; do
    nxdk-cc "${flags[@]}" -D"$macro" -D"main=marvel_smoke_$unit" -c "$src/$unit.c" -o "$work/$unit.obj"
    objs+=("$work/$unit.obj")
done
}
extra=()
if [[ $variant == bug ]]; then
    compile_checks <<'BUG_SPEC'
first_bug_sequence MARVEL_FIRST_BUG_SEQUENCE_TEST
BUG_SPEC
    extra=(-DMARVEL_SMOKE_FIRST_BUG)
else
    compile_checks <<'SPECS'
wave_rules MARVEL_WAVE_RULES_TEST
wave_clock MARVEL_WAVE_CLOCK_TEST
story_result MARVEL_STORY_RESULT_TEST
combat_overlap MARVEL_COMBAT_OVERLAP_TEST
animation_step MARVEL_ANIMATION_STEP_TEST
single_hit MARVEL_SINGLE_HIT_TEST
team_swap MARVEL_TEAM_SWAP_TEST
ground_walk MARVEL_GROUND_WALK_TEST
enemy_combat_gate MARVEL_ENEMY_COMBAT_GATE_TEST
enemy_range MARVEL_ENEMY_RANGE_TEST
enemy_seek MARVEL_ENEMY_SEEK_TEST
SPECS
fi
nxdk-cc "${flags[@]}" "${extra[@]}" -c "$src/smoke_main.c" -o "$work/smoke_main.obj"
lib="$NXDK_DIR/lib"
libs=("$lib/xboxkrnl/libxboxkrnl.lib")
for n in libpdclib winmm libwinapi libnxdk_hal libnxdk libpbkit nxdk_usb libxboxrt libzlib libpng libjpeg; do
    libs+=("$lib/$n.lib")
done
nxdk-link -stack:524288 -map:"$work/main.map" -out:"$work/main.exe" "$work/smoke_main.obj" "${objs[@]}" "${libs[@]}"
"$NXDK_DIR/tools/cxbe/cxbe" -OUT:"$work/default.xbe" '-TITLE:Marvel Recovery Smoke' "$work/main.exe"
python3 - "$work" <<'PY'
from pathlib import Path
import hashlib
import struct
import sys

work = Path(sys.argv[1])
pe = (work / 'main.exe').read_bytes()
pe_off = struct.unpack_from('<I', pe, 0x3c)[0]
if pe[pe_off:pe_off + 6] != b'PE\0\0\x4c\x01':
    raise SystemExit('Expected an i386 executable')
xbe = (work / 'default.xbe').read_bytes()
if xbe[:4] != b'XBEH':
    raise SystemExit('Expected an XBE header')
print(f'Built {len(xbe)} bytes; SHA-256 {hashlib.sha256(xbe).hexdigest()}')
print('Format checks passed; no executable was launched.')
PY
