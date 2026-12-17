# Fractional coverage: synthetic admission check

This is a host test and header only. It does **not** enable a runtime gate,
change either renderer, expand the 224-command queue, submit a GPU packet,
or change any default. There is no console timing or device-parity claim.

From the repository root, with a C11 GCC or Clang toolchain:

    cc -std=c11 -O2 -fno-fast-math xbox/experimental/fraction-rank/test-rank.c -lm -o rank-test && ./rank-test

Only the existing renderer/code/render/driver.h and wire.h packet types
and standard C headers are needed. The test uses assertions; do not disable
them. The header uses the GCC/Clang count-trailing-zero builtins.

## What a pass means

For a whole 400 by 240 ordered, nearest-sampled packet, the first pass marks
possible fractional straight-alpha coverage. Within those regions the second
pass tracks opacity and up to four distinct D24 values, including the seed.
It applies alpha and depth tests before updates. Straight fractional RGB
requires each source-channel product with alpha to be divisible by 255.
An opaque destination makes the destination alpha term integral. This lets
single-round and separately rounded terms agree. Subsequent transparency
is treated conservatively until opacity is established again.

The test compares 4,096 synthetic streams with a scalar per-pixel oracle.
It checks accepted colors, alpha, relevant depth ranks and opacity,
including mirrored axes, swapped UVs, word edges and a partial final word.
Separate cases exercise limits, loss of ownership, malformed data, alpha
and depth rejection, comparison equality and the guard region.

## Contract for any future integration

- Supply immutable input for both passes, the original seed and draw order,
  validated nearest sample coordinates, exact post-shading palettes,
  complete used-index bitsets and a trusted reader. A solid must really
  sample only palette entry zero. The reader must validate ownership on
  every check, fail on stale descriptors or invalid indices, and charge
  any direct-color lookup work. A palette-wide shortcut can skip samples.
- Prove premultiplied blending separately. This checks straight-alpha
  arithmetic only. It does not establish device rounding, resource lifetime,
  display ownership, command capacity or correctness of an upload.
- Provide aligned exclusive scratch of sizeof(FrRank), not a live CPU
  image. Do not reuse or alias input storage. No output image is produced.
  Rejecting the packet means keeping the original complete CPU path.
