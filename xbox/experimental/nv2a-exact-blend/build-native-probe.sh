#!/usr/bin/env bash
# Directly builds a sealed inert synthetic calibration ISO, never runs it.
set -euo pipefail
umask 077
here="$(cd -- "$(dirname -- "$0")" && pwd)"
sdk="$(realpath -- "${1:?SDK parent (nxdk and public-llvm19)}")"
donor="$(realpath -- "${2:?unchanged pressure04 render directory}")"
off="$(realpath -- "${3:?audited offscreen PBKit translation unit}")"
shader="$(realpath -- "${4:?matching assembled vertex program}")"
out="$(realpath -m -- "${5:?fresh private output directory}")"
[[ -d "$(dirname "$out")" && ! -e "$out" ]]
pin(){ [[ "$(sha256sum "$1"|cut -d' ' -f1)" == "$2" ]]; }
pin "$donor/driver.c" 62d526dddddc6b4d5dfc5dc65b478d07a99bdd022d6589ab07276447e28b6816
pin "$donor/driver.h" d6438c7cefa655d46d7fc2e831f77f8809029858ecc9b109e53022e9e7c9342d
pin "$donor/whole-api.h" ccfb9d163def50c4ecf42e2d5c3825cf1d5476df98d09fcec9f34ed55875c668
pin "$donor/wire.h" 286d18aef6c9b59f9776facd776d0b0ff24b73bd23a99e6b6a802ba607c5c179
pin "$off" 3d1114cc6517522aa602b275c919b9597dbd99f53475db786aedfd6e2f606568
pin "$shader" 7e933a194add083ca15111c33b4b46032c7b6f52ccb31d244678cc42f5cea249
export NXDK_DIR="$sdk/nxdk" PATH="$sdk/public-llvm19/bin:$sdk/nxdk/bin:$PATH" LD_LIBRARY_PATH="$sdk/public-llvm19/lib"
[[ "$(git -C "$NXDK_DIR" rev-parse HEAD)" == 848bc0e9b4cfbc07905b95acd63d7a08f82f89dc ]]
l="$NXDK_DIR/lib"
mkdir -m700 -- "$out"
mkdir -m700 "$out/disc"
cp -- "$shader" "$out/pixel.inl"
flags=(-std=gnu11 -O2 -fno-fast-math -ffunction-sections -fdata-sections -I"$out" -I"$donor")
nxdk-cc "${flags[@]}" -I"$l/pbkit" -c "$off" -o "$out/pbkit.obj"
nxdk-cc "${flags[@]}" -c "$donor/driver.c" -o "$out/driver.obj"
nxdk-cc "${flags[@]}" -Werror -c "$here/native-probe.c" -o "$out/probe.obj"
nxdk-link -stack:524288 -map:"$out/probe.map" -out:"$out/probe.exe" "$out"/{probe,driver,pbkit}.obj \
    "$l/xboxkrnl/libxboxkrnl.lib" "$l"/{libpdclib,winmm,libwinapi,libnxdk_hal,libnxdk,libpbkit,libzlib,libxboxrt}.lib >"$out/link.log" 2>&1
"$NXDK_DIR/tools/cxbe/cxbe" -OUT:"$out/disc/default.xbe" '-TITLE:Native Blend Calibration' "$out/probe.exe" \
    >"$out/cxbe.log"
"$NXDK_DIR/tools/extract-xiso/build/extract-xiso" -c "$out/disc" "$out/calibration.iso" >"$out/iso.log"
(
  cd "$out";test "$(find disc -type f | wc -l)" = 1
  sha256sum calibration.iso disc/default.xbe probe.map probe.obj driver.obj pbkit.obj > OUTPUT.sha256
)
cat "$out/OUTPUT.sha256"
