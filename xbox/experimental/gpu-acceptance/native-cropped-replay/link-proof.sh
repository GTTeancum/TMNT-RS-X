#!/usr/bin/env bash
# Links diagnostic only. No console launch, game, public writes, or asset download.
set -euo pipefail
umask 077
here="$(cd -- "$(dirname -- "$0")" && pwd)"
sdk="$(realpath -e -- "${1:?pinned nxdk root}")"
llvm="$(realpath -e -- "${2:?pinned LLVM bin directory}")"
off="$(realpath -e -- "${3:?corrected offscreen PBKit source}")"
shader="$(realpath -e -- "${4:?pinned assembled vertex shader}")"
stage="$(realpath -e -- "${5:?reviewed stage-native output}")"
data="$(realpath -e -- "${6:?verified private capsule directory}")"
out="$(realpath -m -- "${7:?fresh private output directory}")"
expected="${8:?exact capsule receipt directory}"
[[ -d "$(dirname "$out")" && ! -e "$out" ]]
pin(){ [[ "$(sha256sum "$1"|cut -d' ' -f1)" == "$2" ]]; }
pin "$off" 3d1114cc6517522aa602b275c919b9597dbd99f53475db786aedfd6e2f606568
pin "$shader" 7e933a194add083ca15111c33b4b46032c7b6f52ccb31d244678cc42f5cea249
pin "$stage/donor/driver.c" 4d3913fe61bcd0a90ba85ba91904c9c21e562c47f61cb9c9033cd8b03abe25e7
pin "$stage/ticket/driver.c" 99ee552ffb533311b9b892ed0caa8138b73782fef421196422bce393cbec03dc
[[ "$(git -C "$sdk" rev-parse HEAD)" == 848bc0e9b4cfbc07905b95acd63d7a08f82f89dc ]]
export NXDK_DIR="$sdk" PATH="$llvm:$sdk/bin:$PATH"
"$llvm/clang" --version | grep -q "clang version 19.1.7"
(cd "$data"; sha256sum -c "$expected/PRIVATE-INPUT.sha256")
python3 "$here/canonical-pair.py" "$data/PROOF2.PRG" "$data/PROOF3.PRG"
for f in PROOF2.PRG PROOF3.PRG; do
   [[ -f "$data/$f" && ! -L "$data/$f" ]]
   "$expected/host-capsule-oracle" "$data/$f"
done
l="$sdk/lib"
mkdir -m700 -- "$out"; mkdir -m700 "$out/disc"
cp -- "$shader" "$out/pixel.inl"
flags=(-std=gnu11 -O2 -fno-fast-math -fno-strict-aliasing -ffunction-sections -fdata-sections
       -DTMNX_GPU_ONE_PENDING -DTMNX_PRIVATE_COMBAT_PROOF -DTMNX_SINGLE_ARGB -DZ_SOLO -I"$l/zlib/zlib"
       -I"$out" -I"$stage/ticket" -I"$stage/donor" -I"$here")
nxdk-cc "${flags[@]}" -I"$l/pbkit" -c "$off" -o "$out/pbkit.obj"
nxdk-cc "${flags[@]}" -c "$stage/ticket/driver.c" -o "$out/driver.obj"
nxdk-cc "${flags[@]}" -Werror -c "$here/native-ticket.c" -o "$out/ticket.obj"
nxdk-cc "${flags[@]}" -c "$l/nxdk/automount_d.c" -o "$out/automount.obj"
nxdk-link -include:_automount_d_drive -stack:524288 -map:"$out/ticket.map" -out:"$out/ticket.exe" "$out"/{ticket,driver,pbkit,automount}.obj     "$l/xboxkrnl/libxboxkrnl.lib" "$l"/{libpdclib,winmm,libwinapi,libnxdk_hal,libnxdk,libpbkit,libzlib,libxboxrt}.lib >"$out/link.log" 2>&1
"$sdk/tools/cxbe/cxbe" -OUT:"$out/disc/default.xbe" '-TITLE:Private Ordered Combat Proof' "$out/ticket.exe" >"$out/cxbe.log"
cp -- "$data"/PROOF{2,3}.PRG "$out/disc"
"$sdk/tools/extract-xiso/build/extract-xiso" -c "$out/disc" "$out/COMBAT-PROOF.ISO" >"$out/iso.log"
(
  cd "$out";test "$(find disc -type f | wc -l)" = 3
  sha256sum COMBAT-PROOF.ISO disc/default.xbe disc/PROOF2.PRG disc/PROOF3.PRG ticket.map ticket.obj driver.obj pbkit.obj automount.obj > PRIVATE-OUTPUT.sha256
)
cat "$out/PRIVATE-OUTPUT.sha256"
