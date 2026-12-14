# Original Xbox developer build

This directory contains the original Xbox platform code for the shared TMN3DS game in the repository root. It does not contain an emulator, firmware, an Xbox executable, or any game data.

## Check the engine and platform adapters

From the repository root on Linux, with Python 3, GNU Make, GNU patch and a C compiler:

```sh
make -C xbox check
```

This checks all 171 original `source/` and `include/` files against [the upstream revision](https://github.com/LiamTrader43/TMN3DS/tree/8df30cbeaa3f6d7d733ec429f1e96e21a118225c), applies the Xbox-only patch to a temporary tree, and runs synthetic display, audio mixer and audio-device ownership tests. It does not launch a game or measure frame rate.

## Build the executable

Use Linux and [nxdk's build prerequisites](https://github.com/XboxDev/nxdk#readme). The port targets 32-bit x86 on the original Xbox, not Xbox 360. Initialize nxdk **and its submodules** at the tested revision; the HAL and SDL audio patches deliberately reject unexpected source. Clang/LLVM 19.1.7 was used for the emulator-tested builds.

```sh
git clone https://github.com/XboxDev/nxdk.git ../nxdk
git -C ../nxdk checkout 848bc0e9b4cfbc07905b95acd63d7a08f82f89dc
git -C ../nxdk submodule update --init --recursive
export NXDK_DIR="$(cd ../nxdk && pwd)"
export PATH="$NXDK_DIR/bin:$PATH"
make -C xbox sdk-libs
make -C xbox
```

The local code-only output is `xbox/build/disc/default.xbe`. The XBE mounts authored data read-only at `D:\TMN3DS\`. Use the upstream Data Builder with your own supported Windows copy; do not distribute its output. The engine checkout is unchanged, and the adapter build does not patch the nxdk checkout (the SDK’s own build creates its libraries there). There is no endorsed console installation procedure or released XBE at this stage.

## Prepare your own data

After [TMN3DS Data Builder](https://github.com/LiamTrader43/TMN3DS/releases) finishes with your own compatible PC game, point the Xbox packer at its generated **TMN3DS** directory. Supply a new, non-existent output directory whose parent already exists:

```sh
python3 xbox/tools/pack-xbox-data.py /path/to/builder-output/3ds/TMN3DS xbox/build/disc/TMN3DS --format scz1
```

Run the local executable build first to create `xbox/build/disc`. The packer preserves the data tree, copies other files byte-for-byte and re-encodes only eligible indexed sprite or stage sheets whose decoded texels are identical. It never overwrites the input or merges into an existing output directory. The resulting directory still contains copyrighted game data: keep it local, not in Git or a public release. A successful pack does not by itself establish any episode works on Xbox.

## What changes on Xbox

The build compiles 60 shared C units. It keeps the original frontend → Story → game loop, collisions, enemy waves and authored levels. An out-of-tree patch adapts heap/paths, limits the intro's read-ahead for shared RAM, adds a lossless texture-import format, and services the existing music queue while software drawing takes time. These do not introduce alternate rooms, scripted play or game-specific replacements. The Xbox side supplies graphics, sound, input, files, threading and timing. Graphics use the cached CPU renderer and actual display framebuffer, not an experimental GPU backend. The default audio backend is the analogue AC97 path tested in xemu; `AUDIO_BACKEND=irq make -C xbox` selects the alternative interrupt path. Neither is a physical console certification.

The original GPLv3 license remains at [the root](../LICENSE). Files carrying their own notices retain those notices. At build time the Xbox HAL and SDL changes apply only to local, pinned nxdk source copies, retaining their original headers. TMN3DS is by LiamTrader43; nxdk is by XboxDev and contributors. Shredder’s Revenge is by Tribute Games and Dotemu; the game, its artwork, audio and trademarks are not supplied or licensed by this port.
