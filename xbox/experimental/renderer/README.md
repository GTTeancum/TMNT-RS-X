# Opt-in Xbox GPU renderer

This is a developer build of the same game, not a release or a new gameplay implementation. The ordinary `make -C xbox` target still uses the cached CPU renderer. This optional target keeps the original menus, game loop, audio and stage data; it changes how frames reach the TV.

## Build

Use the Linux toolchain and exact open-source nxdk revision in [the Xbox build instructions](../../README.md). Build the SDK libraries first, including SDL2, as described there. You also need a host C compiler (`cc`), Python 3.9 or newer, GNU patch, Bash and the LLVM tools in your PATH.

From the repository root, give the script a **new** directory whose parent already exists:

```sh
bash xbox/experimental/renderer/build.sh /path/to/new-gpu-build
```

On success the local output is `disc/default.xbe`. The script does not change the checkout or SDK. It checks the original shared source and applies the ordinary Xbox platform patches. In its separate build directory it stages the graphics overlay, compiles a vertex program with tools from your SDK, and prepares an offscreen PBKit implementation from that exact SDK. The runtime, not both display providers, owns the video output address. There is no bundled SDK, firmware or game data. Use the same privately prepared data as for the default Xbox target.

## What runs

* Eligible ordered sprite draws use the NV2A. Immutable indexed sheets are uploaded in complete 8×8 tiles and reused. A palette already borrowed by a queued draw is kept until that draw is done.
* Some translucent draws cannot reproduce the original 8-bit rounding directly. The renderer can recompose their affected regions with the original sprite renderer, upload the exact colors, and submit the corresponding depth coverage without reading the GPU surface. It limits this work to 8 rectangles, 24,000 pixels, 112 KiB of staging and 96 extra depth rectangles; these bounds are a policy, not a promise every frame fits.
* Frames with unsupported state, unavailable memory, excess work or unqualified source lifetimes use the cached CPU path in original draw order. CPU and GPU display buffers are separate. The public build does not pause play to compare pixels, capture the screen or drive a controller.

A successful cross-build and passing host tests do **not** establish visual parity throughout Episode 1, full speed on a 64 MiB original Xbox, or smoother audio. The GPU path stays opt-in while those are being checked. The host controls listed in [experimental graphics](../README.md) exercise material, tile and palette behavior without game assets.

To test admitting all texture mirrors together before upload, prefix the same build command with `TMNT_GPU_DEFER_UPLOAD=1`. The default experimental configuration stays unchanged; use a new build folder for each setting. See [the memory policy and standalone tests](../README.md).

### Lossless texture windows

Add `TMNT_GPU_L8_WINDOW=1` alongside `TMNT_GPU_DEFER_UPLOAD=1` to let the renderer upload a smaller part of an indexed texture when a complete set of full sheets does not fit. This does **not** resize or downsample artwork. The renderer keeps the original texels, palette, draw order, and depth. It checks every draw that would use a cropped sheet; if their sampling coordinates cannot be preserved, the ordinary full sheet or CPU renderer remains available. Reused or moving windows may still incur uploads.

The options are off by default. An instrumented test matched the CPU reference and the displayed 640×480 picture on two actual Episode 1 combat frames in a 64 MiB emulator. The sampled menu stayed on the CPU. These are individual fidelity checks, not proof of overall performance or stock hardware speed.

For an additional cache-pressure experiment, set `TMNT_GPU_REDUCE_EVICTIONS=1` together with both window options above. If the normal full-sheet plan fits only by discarding idle texture copies, this option tries the largest lossless savings first. It probes at most six candidates, keeps the original sampling checks, and never lowers the 8 MiB reserve. It is off by default. Host allocator tests are not whole-game timing or an Xbox certification.

### Bounded command queue (opt-in)

Set `TMNT_GPU_PACKET_QUEUE=1` to append each retired sprite batch to the existing 128 KiB command buffer rather than resetting it unconditionally. The producer reserves a wrap word and restores the drawing target before the next batch. It still waits for the GPU before reusing memory and keeps the displayed page separate. This changes submission, not texture fidelity, simulation, or audio. It is off by default; it is not a stock-console performance claim.
