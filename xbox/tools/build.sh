#!/usr/bin/env bash
# Code-only original Xbox executable; never packages owned game data.
set -euo pipefail
x=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath -e "${1:-$x/build}"); root=$(realpath -e "${2:-$x/..}")
stage="$build/stage"
marker="$stage/.tmnt-xbox-stage"
if [[ ! -f "$marker" || -L "$marker" ]] ||
   ! { IFS= read -r stage_profile && IFS= read -r stage_composition; } < "$marker" ||
   [[ "$stage_composition" != 'TMNX recovered composition v6: direct IGR and frame optimization' ]]; then
  echo 'Missing or stale composed engine stage. Use the matching prepare.py.' >&2
  exit 2
fi
case "$stage_profile" in
  'TMNT-RS-X staged engine') staged_coop=0 ;;
  'TMNT-RS-X staged engine local co-op') staged_coop=1 ;;
  *) echo 'Unrecognized staged engine profile.' >&2; exit 2 ;;
esac
if [[ -n ${LOCAL_COOP:-} && "${LOCAL_COOP:-}" != "$staged_coop" ]]; then
  echo 'LOCAL_COOP disagrees with the staged engine. Re-stage before linking.' >&2
  exit 2
fi

# Conservative validity/old sampling control. Use an explicit qualification
# profile to vary the unverified indexed and tiled-depth optimizations.
legacy=${LEGACY_INDEXED_SAMPLING:-1}
tiles=${TILE_DEPTH:-0}
observe=${IGR_OBSERVE:-0}
igr=${IGR_ACTIVE:-0}
trace_capture=${FRAME_TRACE:-0}
shadow_lanes=${FLAT_SHADOW_LANES:-0}
band_sweep=${COOKED_BAND_SWEEP:-0}
fixed_rows=${FIXED_SCANOUT_ROWS:-0}
stage_color=${STAGE_COLOR_CACHE:-0}
stage_merge=${STAGE_MERGE:-0}
audio=${AUDIO_BACKEND:-analog}
hub=${XEMU_XID_HUB:-0}
indexed_sampling=()
case "$legacy" in
  0) ;;
  1) indexed_sampling+=(-DTMNX_LEGACY_INDEXED_SAMPLING=1) ;;
  *) echo 'LEGACY_INDEXED_SAMPLING must be 0 or 1.' >&2; exit 2 ;;
esac
tile_depth=()
case "$tiles" in
  0) ;;
  1) tile_depth+=(-DTMNX_TILE_DEPTH=1) ;;
  *) echo 'TILE_DEPTH must be 0 or 1.' >&2; exit 2 ;;
esac
igr_runtime=()
case "$observe" in
  0) ;;
  1) igr_runtime+=(-DTMNX_IGR_OBSERVE) ;;
  *) echo 'IGR_OBSERVE must be 0 or 1 (chord observation only).' >&2; exit 2 ;;
esac
igr_active=()
case "$igr" in
  0) ;;
  1) [[ "$observe" == 0 ]] || { echo 'IGR_ACTIVE=1 and IGR_OBSERVE=1 are mutually exclusive.' >&2; exit 2; }
     [[ "$audio" == analog ]] || { echo 'IGR_ACTIVE=1 requires the single-publisher analog backend.' >&2; exit 2; }
     igr_active+=(-DTMNX_IGR_ACTIVE=1) ;;
  *) echo 'IGR_ACTIVE must be 0 or 1 (actual dashboard return).' >&2; exit 2 ;;
esac
case "$audio" in
  analog|irq) ;;
  *) echo 'AUDIO_BACKEND must be analog or irq.' >&2; exit 2 ;;
esac
case "$hub" in
  0) ;;
  1) [[ "$staged_coop" == 1 ]] || { echo 'XEMU_XID_HUB=1 requires a LOCAL_COOP=1 stage.' >&2; exit 2; } ;;
  *) echo 'XEMU_XID_HUB must be 0 or 1.' >&2; exit 2 ;;
esac

frame_trace=()
case "$trace_capture" in
  0) ;;
  1) frame_trace+=(-DTMNX_FRAME_TRACE=1) ;;
  *) echo 'FRAME_TRACE must be 0 or 1 (bounded frozen in-memory Story trace).' >&2; exit 2 ;;
esac
flat_shadow=()
case "$shadow_lanes" in
  0) ;;
  1) flat_shadow+=(-DTMNX_FLAT_SHADOW_LANES=1) ;;
  *) echo 'FLAT_SHADOW_LANES must be 0 or 1.' >&2; exit 2 ;;
esac

cooked_sweep_flag=()
case "$band_sweep" in
  0) ;;
  1) [[ "$tiles" == 1 && "$legacy" == 0 ]] || { echo 'COOKED_BAND_SWEEP=1 requires TILE_DEPTH=1 and LEGACY_INDEXED_SAMPLING=0.' >&2; exit 2; }
     cooked_sweep_flag+=(-DTMNX_COOKED_BAND_SWEEP=1) ;;
  *) echo 'COOKED_BAND_SWEEP must be 0 or 1.' >&2; exit 2 ;;
esac
fixed_rows_flag=()
case "$fixed_rows" in
  0) ;;
  1) fixed_rows_flag+=(-DTMNX_FIXED_SCANOUT_ROWS=1) ;;
  *) echo 'FIXED_SCANOUT_ROWS must be 0 or 1.' >&2; exit 2 ;;
esac

stage_color_flag=()
case "$stage_color" in
  0) ;;
  1) [[ "$tiles" == 1 && "$legacy" == 0 ]] || { echo 'STAGE_COLOR_CACHE=1 requires TILE_DEPTH=1 and LEGACY_INDEXED_SAMPLING=0.' >&2; exit 2; }
     stage_color_flag+=(-DTMNX_STAGE_COLOR_CACHE=1) ;;
  *) echo 'STAGE_COLOR_CACHE must be 0 or 1.' >&2; exit 2 ;;
esac
stage_merge_flag=()
case "$stage_merge" in
  0) ;;
  1) stage_merge_flag+=(-DTMNX_STAGE_MERGE=1) ;;
  *) echo 'STAGE_MERGE must be 0 or 1.' >&2; exit 2 ;;
esac

# Frozen record identifies the source controls actually linked. Values have
# already been bounded individually above.
trace_profile=$((staged_coop | (legacy << 1) | (tiles << 2) | (hub << 3) | (observe << 4) | (shadow_lanes << 6) | (igr << 7) | (band_sweep << 8) | (fixed_rows << 9) | (stage_color << 10) | (stage_merge << 11)))
if [[ "$audio" == analog ]]; then trace_profile=$((trace_profile | 32)); fi

: "${NXDK_DIR:?Set NXDK_DIR to the pinned nxdk checkout; see xbox/README.md.}"
NXDK_DIR=$(cd "$NXDK_DIR" && pwd); export NXDK_DIR
pin=848bc0e9b4cfbc07905b95acd63d7a08f82f89dc
if [[ $(git -C "$NXDK_DIR" rev-parse HEAD) != "$pin" ]]; then
  printf 'This Xbox HAL/audio patch expects nxdk %s. See xbox/README.md.\n' "$pin" >&2; exit 2
fi
export PATH="$NXDK_DIR/bin:$PATH"
for cmd in python3 clang nxdk-cc nxdk-link; do command -v "$cmd" >/dev/null || { echo "Missing $cmd" >&2; exit 2; }; done
lib="$NXDK_DIR/lib"; sdl="$lib/sdl/SDL2"
names=(libpdclib winmm libwinapi libnxdk_hal libnxdk libnxdk_automount_d libpbkit nxdk_usb libxboxrt libzlib libpng libjpeg libSDL2)
libs=("$lib/xboxkrnl/libxboxkrnl.lib"); for k in "${names[@]}"; do libs+=("$lib/$k.lib"); done
for f in "${libs[@]}" "$NXDK_DIR/tools/cxbe/cxbe"; do [[ -f "$f" ]] || { echo "Missing $(basename "$f"); run make -C xbox sdk-libs with the SDK toolchain active." >&2; exit 2; }; done
mkdir -p "$build/obj" "$build/disc"
obj="$build/obj"
python3 "$x/tools/stage-sdk-video.py" "$lib/hal/video.c" "$obj/hal_single_scanout.c"
python3 "$x/tools/stage-sdk-audio.py" "$lib/hal/audio.c" "$sdl/src/audio/xbox/SDL_xboxaudio.c" "$obj"
if [[ "$audio" == analog ]]; then
  python3 "$x/tools/patch-analog.py" "$obj"
fi
if [[ "$igr" == 1 ]]; then
  python3 "$x/tools/stage-sdk-igr-audio.py" "$obj"
fi

flags=(-std=gnu11 -ffunction-sections -fdata-sections -fno-fast-math -Wno-unused-command-line-argument -DTMNX_XBOX "${igr_active[@]}")
coop_usb_include=()
if [[ "$staged_coop" == 1 ]]; then
  flags+=(-DTMNX_LOCAL_COOP)
  coop_usb_include=(-I"$lib/usb/libusbohci/inc" -I"$lib/usb/libusbohci_xbox" '-DUSBH_USE_EXTERNAL_CONFIG="usbh_config_xbox.h"')
fi
if [[ "$hub" == 1 ]]; then
  coop_usb_include+=(-DTMNX_XEMU_XID_HUB=1)
fi
includes=(-I"$x/compat" -I"$x/include" -I"$stage/include" -I"$stage/source")
shared=("${flags[@]}" -O1 -D__3DS__ "${includes[@]}" -include "$x/compat/posix.h" -include "$x/compat/fs-wrap.h" -Werror=implicit-function-declaration)
# No playtest cheats, debug-room entrypoints, recorder overrides or scripted inputs.
objects=(); skip='^(libctru_apt|crash|drawcall|pal)$'; n=0
for f in "$stage"/source/*.c; do
  k=$(basename "$f" .c); [[ $k =~ $skip ]] && continue
  entry=()
  [[ $k != main ]] || entry=(-Dmain=tmnxGameMain)
  if [[ $k == game ]]; then entry+=("${frame_trace[@]}"); fi
  if [[ $k == stage ]]; then entry+=("${stage_merge_flag[@]}"); fi
  nxdk-cc "${shared[@]}" "${entry[@]}" -c "$f" -o "$obj/$k.obj"; objects+=("$obj/$k.obj"); n=$((n+1))
done
[[ $n == 60 ]]
platform=("${flags[@]}" -O2 -DXBOX "${includes[@]}" -I"$sdl/include" -I"$x/render" -I"$x/sound")
for k in xbox_fs tmnx_assets decimal install-check install-entry; do
  nxdk-cc "${platform[@]}" -c "$x/src/$k.c" -o "$obj/$k.obj"; objects+=("$obj/$k.obj")
done
nxdk-cc "${flags[@]}" -O2 -fno-builtin -c "$x/src/memory.c" -o "$obj/memory.obj"
nxdk-cc "${platform[@]}" "${coop_usb_include[@]}" "${igr_runtime[@]}" "${frame_trace[@]}" "${fixed_rows_flag[@]}" -O1 -DTMNX_ADAPTIVE_SCANOUT -c "$x/src/runtime.c" -o "$obj/runtime.obj"
# The MMX ABI changes with tile_depth, so use the same option on both TUs.
# Keep MMX out of the x87-bearing renderer, and keep both outside LTO.
nxdk-cc "${platform[@]}" "${indexed_sampling[@]}" "${frame_trace[@]}" "${tile_depth[@]}" "${flat_shadow[@]}" "${cooked_sweep_flag[@]}" "${stage_color_flag[@]}" -D__3DS__ -O1 -mno-mmx -fno-lto -DTMNX_TD_TARGET -DTMNX_A8_DEPTH_EXPERIMENT -DTMNX_RASTER_LANES -DTMNX_SHADER_TABLE -DTMNX_DEPTH_LANES -DTMNX_XBOX_MMX_KERNELS -c "$x/render/render.c" -o "$obj/render.obj"
nxdk-cc "${platform[@]}" "${tile_depth[@]}" "${flat_shadow[@]}" "${cooked_sweep_flag[@]}" -D__3DS__ -O1 -mmmx -fno-lto -c "$x/render/raster-mmx.c" -o "$obj/raster-mmx.obj"
nxdk-cc "${platform[@]}" "${stage_color_flag[@]}" -D__3DS__ -DTMNX_TD_TARGET -DTMNX_SCX_DEFLATE -DZ_SOLO -I"$lib/zlib/zlib" -c "$x/render/textures.c" -o "$obj/textures.obj"
nxdk-cc "${platform[@]}" "${frame_trace[@]}" -c "$x/sound/ndsp_xbox.c" -o "$obj/ndsp_xbox.obj"
if [[ "$trace_capture" == 1 ]]; then
  nxdk-cc "${platform[@]}" "${frame_trace[@]}" "-DTMNX_TRACE_PROFILE=$trace_profile" -c "$x/src/frame-trace.c" -o "$obj/frame-trace.obj"
  objects+=("$obj/frame-trace.obj")
fi
nxdk-cc "${flags[@]}" -O2 -c "$obj/hal_single_scanout.c" -o "$obj/hal_single_scanout.obj"
nxdk-cc "${flags[@]}" -O2 -I"$x/include" -c "$obj/hal_audio_release.c" -o "$obj/hal_audio_release.obj"
nxdk-cc "${flags[@]}" -O2 -DXBOX -I"$x/sound" -I"$sdl/include" -iquote "$sdl/src/audio/xbox" -c "$obj/sdl_xbox_audio_release.c" -o "$obj/sdl_xbox_audio_release.obj"
for k in memory runtime render raster-mmx textures ndsp_xbox hal_single_scanout hal_audio_release sdl_xbox_audio_release; do objects+=("$obj/$k.obj"); done
nxdk-link -include:_automount_d_drive -stack:524288 -map:"$build/main.map" -out:"$build/main.exe" "${objects[@]}" "${libs[@]}"
"$NXDK_DIR/tools/cxbe/cxbe" -OUT:"$build/disc/default.xbe" '-TITLE:TMNT-RS-X' "$build/main.exe"
printf 'Built %s (code only; no game data).\n' "$build/disc/default.xbe"
printf 'Source options: co-op=%s xemu-XID-hub-bridge=%s legacy-indexed=%s tile-depth=%s audio=%s IGR-observe-only=%s frame-trace=%s flat-shadow-lanes=%s IGR-active=%s cooked-band-sweep=%s fixed-scanout-rows=%s stage-color-cache=%s stage-merge=%s\n' "$staged_coop" "$hub" "$legacy" "$tiles" "$audio" "$observe" "$trace_capture" "$shadow_lanes" "$igr" "$band_sweep" "$fixed_rows" "$stage_color" "$stage_merge"
