#!/usr/bin/env bash
# Link an original Xbox executable from the pristine, platform-staged TMN3DS shared C sources.
set -euo pipefail
x=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath -e "${1:-$x/build}"); root=$(realpath -e "${2:-$x/..}")
test -f "$build/stage/.tmnt-xbox-stage"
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
obj="$build/obj"; stage="$build/stage"
python3 "$x/tools/stage-sdk-video.py" "$lib/hal/video.c" "$obj/hal_single_scanout.c"
python3 "$x/tools/stage-sdk-audio.py" "$lib/hal/audio.c" "$sdl/src/audio/xbox/SDL_xboxaudio.c" "$obj"
case "${AUDIO_BACKEND:-analog}" in
  analog) python3 "$x/tools/patch-analog.py" "$obj";;
  irq) ;;
  *) echo 'AUDIO_BACKEND must be analog or irq' >&2; exit 2;;
esac
flags=(-std=gnu11 -ffunction-sections -fdata-sections -fno-fast-math -Wno-unused-command-line-argument -DTMNX_XBOX)
coop_usb_include=()
if grep -Fxq 'TMNT-RS-X staged engine local co-op' "$stage/.tmnt-xbox-stage"; then
  flags+=(-DTMNX_LOCAL_COOP)
  coop_usb_include=(-I"$lib/usb/libusbohci/inc" -I"$lib/usb/libusbohci_xbox" '-DUSBH_USE_EXTERNAL_CONFIG="usbh_config_xbox.h"')
fi
case "${XEMU_XID_HUB:-0}" in
  0) ;;
  1)
    [[ ${#coop_usb_include[@]} -gt 0 ]] || { echo 'XEMU_XID_HUB=1 requires a LOCAL_COOP=1 stage.' >&2; exit 2; }
    coop_usb_include+=(-DTMNX_XEMU_XID_HUB=1) ;;
  *) echo 'XEMU_XID_HUB must be 0 or 1.' >&2; exit 2 ;;
esac
includes=(-I"$x/compat" -I"$x/include" -I"$stage/include" -I"$stage/source")
shared=("${flags[@]}" -O1 -D__3DS__ "${includes[@]}" -include "$x/compat/posix.h" -include "$x/compat/fs-wrap.h" -Werror=implicit-function-declaration)
# No playtest cheats, debug-room entrypoints, recorder overrides or scripted inputs.
objects=(); skip='^(libctru_apt|crash|drawcall|pal)$'; n=0
for f in "$stage"/source/*.c; do
  k=$(basename "$f" .c); [[ $k =~ $skip ]] && continue
  entry=()
  [[ $k != main ]] || entry=(-Dmain=tmnxGameMain)
  nxdk-cc "${shared[@]}" "${entry[@]}" -c "$f" -o "$obj/$k.obj"; objects+=("$obj/$k.obj"); n=$((n+1))
done
[[ $n == 60 ]]
platform=("${flags[@]}" -O2 -DXBOX "${includes[@]}" -I"$sdl/include" -I"$x/render" -I"$x/sound")
for k in xbox_fs decimal install-check install-entry; do nxdk-cc "${platform[@]}" -c "$x/src/$k.c" -o "$obj/$k.obj"; objects+=("$obj/$k.obj"); done
nxdk-cc "${flags[@]}" -O2 -fno-builtin -c "$x/src/memory.c" -o "$obj/memory.obj"
nxdk-cc "${platform[@]}" "${coop_usb_include[@]}" -O1 -DTMNX_ADAPTIVE_SCANOUT -c "$x/src/runtime.c" -o "$obj/runtime.obj"
nxdk-cc "${platform[@]}" -D__3DS__ -O1 -DTMNX_TD_TARGET -DTMNX_A8_DEPTH_EXPERIMENT -DTMNX_RASTER_LANES -DTMNX_SHADER_TABLE -DTMNX_DEPTH_LANES -c "$x/render/render.c" -o "$obj/render.obj"
nxdk-cc "${platform[@]}" -D__3DS__ -DTMNX_TD_TARGET -DTMNX_SCX_DEFLATE -DZ_SOLO -I"$lib/zlib/zlib" -c "$x/render/textures.c" -o "$obj/textures.obj"
nxdk-cc "${platform[@]}" -c "$x/sound/ndsp_xbox.c" -o "$obj/ndsp_xbox.obj"
nxdk-cc "${flags[@]}" -O2 -c "$obj/hal_single_scanout.c" -o "$obj/hal_single_scanout.obj"
nxdk-cc "${flags[@]}" -O2 -c "$obj/hal_audio_release.c" -o "$obj/hal_audio_release.obj"
nxdk-cc "${flags[@]}" -O2 -DXBOX -I"$x/sound" -I"$sdl/include" -iquote "$sdl/src/audio/xbox" -c "$obj/sdl_xbox_audio_release.c" -o "$obj/sdl_xbox_audio_release.obj"
for k in memory runtime render textures ndsp_xbox hal_single_scanout hal_audio_release sdl_xbox_audio_release; do objects+=("$obj/$k.obj"); done
nxdk-link -include:_automount_d_drive -stack:524288 -map:"$build/main.map" -out:"$build/main.exe" "${objects[@]}" "${libs[@]}"
"$NXDK_DIR/tools/cxbe/cxbe" -OUT:"$build/disc/default.xbe" '-TITLE:TMNT-RS-X' "$build/main.exe"
echo "Built $build/disc/default.xbe (code only; no game data)."
