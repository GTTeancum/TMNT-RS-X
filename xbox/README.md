# Original Xbox developer build

This directory contains the original Xbox platform code for the shared TMN3DS game in the repository root. It does not contain an emulator, firmware, an Xbox executable, or any game data.

## Check the engine and platform adapters

From the repository root on Linux, with Python 3, GNU Make, GNU patch and a C compiler:

```sh
make -C xbox check
```

This checks all 171 original `source/` and `include/` files against [the upstream revision](https://github.com/LiamTrader43/TMN3DS/tree/8df30cbeaa3f6d7d733ec429f1e96e21a118225c), applies the Xbox-only patch to a temporary tree, and runs synthetic platform, data-packer and install-preflight tests. It does not launch a game or measure frame rate.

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

The local code-only output is `xbox/build/disc/default.xbe`. The XBE mounts authored data read-only at `D:\TMN3DS\`. Use the upstream Data Builder with your own supported Windows copy; do not distribute its output. The engine checkout is unchanged, and the adapter build does not patch the nxdk checkout (the SDK’s own build creates its libraries there). There is no released XBE; the install below is for a local developer build.

## Display on original Xbox

Set **Normal (4:3)** or **Widescreen** in the Xbox dashboard. With a compatible
HD AV/component setup on NTSC, enable 480p for progressive output; with it
disabled, nxdk chooses the compatible interlaced mode. Composite, RF, SCART,
and S-Video use interlaced output with their applicable TV standard; PAL
retains the dashboard's PAL-50/PAL-60 choice. The game does not enable 720p,
force a timing, or change dashboard settings.

| TV aspect | Output raster | Centered game image |
|---|---|---|
| 4:3 | 640×480 | 640×384 at (0, 48), bars above and below |
| 16:9 anamorphic | 640×480 | 600×480 at (20, 0), bars left and right |

Both use the original 400×240 game image. The 16:9 layout expects the TV or
capture input to display the 480-line signal as 16:9; select that aspect on
the display if it does not switch automatically. Normal or Letterbox
settings, ambiguous aspect flags, and VGA keep 4:3. If the encoder reports
no usable mode, the game does not guess an incompatible signal.

`make -C xbox check` tests both aspect rectangles and cached scanout behavior.
With the pinned SDK checked out, `make -C xbox check-video-hal` checks the
actual staged HAL timing selector and mode words passed to a mocked Xbox
kernel. Neither those checks nor an xemu window-aspect setting prove the
physical 480i/480p signal.

## Prepare your own data

After [TMN3DS Data Builder](https://github.com/LiamTrader43/TMN3DS/releases) finishes with your own compatible PC game, point the Xbox packer at its generated **TMN3DS** directory. Supply a new, non-existent output directory whose parent already exists:

```sh
python3 xbox/tools/pack-xbox-data.py /path/to/builder-output/3ds/TMN3DS xbox/build/disc/TMN3DS --format scz1
```

Run the local executable build first to create `xbox/build/disc`. The packer preserves the data tree, copies other files byte-for-byte and re-encodes only eligible indexed sprite or stage sheets whose decoded texels are identical. It never overwrites the input or merges into an existing output directory. The resulting directory still contains copyrighted game data: keep it local, not in Git or a public release. A successful pack does not by itself establish any episode works on Xbox.

## Clean install and Story saves

1. Build the XBE and prepare the Xbox data as above. Do not point the Xbox packer at the raw PC install.
2. For a homebrew-capable original Xbox, copy the local build folder to a folder
   such as `F:\Games\TMNT-RS-X` and launch `default.xbe` through your dashboard.
   In xemu, use that same folder as the root of a local XISO and use a separately
   configured test HDD. Do not put the private game data in Git.
3. Confirm the resulting layout, with no extra `3ds` directory or nested second
   `TMN3DS` folder:

   ```text
   TMNT-RS-X/
     default.xbe
     TMN3DS/
       menu/
       stage/
       ...other prepared data directories...
   ```

A normal start enters the original opening/title flow. If a required menu or
overworld file is missing, unreadable or fails its basic format check, the launcher
names the first affected file and stops before loading or modifying saves.
Correct the layout or rebuild the data from your PC copy, then relaunch.
The preflight checks for string and character records in `menu/Frontend.txt`,
checks the `TMNU` header and control count in `menu/MainMenu.mnu`,
`menu/CharacterSelect.mnu` and `menu/WorldMap.mnu`, and checks the stage header
and version in `stage/WorldMap.stg`. It also checks that `worldmap.txt` at the
data root contains a waypoint record with at least 16 tab-separated fields.
It does not validate the whole map, linked assets, or optional DLC.

The current developer build keeps Story progress in
`E:\UDATA\544D4E01\story.sav`, separate from the read-only data folder. Keep
that directory when updating your install. For clean-install testing, use a
fresh test HDD rather than deleting or replacing anyone's existing save. The
original game writes progress at its existing save points; reaching a stage
without hitting a save point is not a persistence test. To check a saved
unlock, exit the title entirely, relaunch, choose **Story → Continue**, pick a
hero, and verify the current node and the route to Episode 2 on the map
without entering that episode. A locally seeded completion can exercise
write/resume but does not verify the Episode 1 playthrough or results screen.

## What changes on Xbox

The build compiles 60 shared C units. It keeps the original frontend → Story → game loop, collisions, enemy waves and authored levels. An out-of-tree patch adapts heap/paths, limits the intro's read-ahead for shared RAM, adds a lossless texture-import format, and services the existing music queue while software drawing takes time. These do not introduce alternate rooms, scripted play or game-specific replacements. The Xbox side supplies graphics, sound, input, files, threading and timing. Graphics use the cached CPU renderer and actual display framebuffer, not an experimental GPU backend. The default audio backend is the analogue AC97 path tested in xemu; `AUDIO_BACKEND=irq make -C xbox` selects the alternative interrupt path. Neither is a physical console certification.

The original GPLv3 license remains at [the root](../LICENSE). Files carrying their own notices retain those notices. At build time the Xbox HAL and SDL changes apply only to local, pinned nxdk source copies, retaining their original headers. TMN3DS is by LiamTrader43; nxdk is by XboxDev and contributors. Shredder’s Revenge is by Tribute Games and Dotemu; the game, its artwork, audio and trademarks are not supplied or licensed by this port.
