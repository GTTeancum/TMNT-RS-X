#!/usr/bin/env bash
# Requires absolute path to the separately sealed reference source (stage + xbox). No asset files are read.
set -euo pipefail
cd "$(dirname "$0")/.."
ref=${1:?usage: run-preview-host.sh /absolute/path/to/reference/source}
out=${2:-out}
mkdir -p "$out"
cc=${CC:-cc}
flags=(-std=gnu11 -O1 -g -Wall -Wextra -Werror=implicit-function-declaration -Wno-unused-parameter
       -ffunction-sections -fdata-sections -fno-omit-frame-pointer -fno-pie -no-pie -fno-fast-math
       -DTMNX_XBOX -DTMNX_LOCAL_COOP -D__3DS__ -fsanitize=address,undefined
       -I"$ref/xbox/include" -I"$ref/xbox/compat" -I"$ref/stage/source" -I"$ref/stage/include")
"$cc" "${flags[@]}" tests/preview-host.c "$ref/stage/source/anim.c" "$ref/stage/source/animdata.c" \
  -Wl,--gc-sections,--wrap=malloc,--wrap=calloc,--wrap=free -lm -o "$out/preview-host"
# The sandbox prevents LSan from attaching. The malloc/calloc/free wrappers explicitly verify
# zero outstanding allocations and no double free; ASan and UBSan still check accesses.
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 "$out/preview-host"
