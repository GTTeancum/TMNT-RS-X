#!/usr/bin/env bash
# Headless original-engine checks. Does not touch save files, emulator or owned data.
set -euo pipefail
xbox=$(cd "$(dirname "$0")/.." && pwd)
root=$(cd "$xbox/.." && pwd)
assets=$(realpath -e "${1:?Give the already prepared, privately owned TMN3DS data directory}")
out=$(realpath -m "${2:?Give a fresh build directory inside this private checkout}")
case "$out" in "$root"/?*) ;; *) echo "Output must be inside $root" >&2; exit 2;; esac
mkdir -p "$out"
stage="${3:-$root/coop-build/stage}"
grep -Fxq 'TMNT-RS-X staged engine local co-op' "$stage/.tmnt-xbox-stage"
cc="${CC:-cc}"
flags=(-O1 -std=c11 -Wall -Wextra -Werror=implicit-function-declaration -Wno-unused-function -Wno-unused-parameter -ffp-contract=off -include strings.h)
units=(player physics camera animdata character combat combatring scene random enemy projectile breakable camblock
       spawner tintedflash trigger fx particles cutscene pickup spawncoord hazard autoscroll vehicle statichazard
       roomexit stageroom minigame exotic challenge howtoplay achievements survival lz11)
"$cc" "${flags[@]}" -I"$xbox/include" "$xbox/tools/test-local-coop-input.c" -o "$out/input"
"$out/input"
build_case() {
  local source=$1 binary=$2
  shift 2
  local files=()
  for unit in "${units[@]}"; do files+=("$source/source/$unit.c"); done
  "$cc" "${flags[@]}" "$@" -I"$xbox/include" -I"$xbox/compat" -I"$source/include" -I"$source/source" \
    "$xbox/tools/test-local-coop-scene.c" "${files[@]}" -lm -o "$out/$binary"
}
build_case "$stage" party
build_case "$root" original -DCOOP_SOLO_BASELINE
"$out/original" "$assets" solo >"$out/original-solo.tsv"
"$out/party" "$assets" solo >"$out/staged-solo.tsv"
cmp "$out/original-solo.tsv" "$out/staged-solo.tsv"
printf 'Byte-identical original vs staged solo gameplay-state traces: '
wc -l <"$out/staged-solo.tsv"
stdbuf -oL "$out/party" "$assets" party | tee "$out/party-evidence.txt"
