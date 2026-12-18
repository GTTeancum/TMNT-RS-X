# Marvel Cosmic Invasion: original Xbox investigation

This is a separate Marvel experiment, not a TMNT feature. No playable Xbox game target here yet. Keep TMNT gameplay, build tooling, save format, and release branches unchanged. The working branch is `dot-b/marvel-re`; do not merge this scaffold into a TMNT release.

## Integration findings

These are behavioral notes from static inspection of the retail PC copy. They do not establish runtime parity.

| System | Design constraint for the port |
| --- | --- |
| Team ownership | A pad controls a team, not a single mutable character. Keep hero HP, energy, ammunition and palette in separate persistent slots. An assist can activate the reserve actor without transferring input. A swap changes the active slot and starts an authored entry action. |
| Combat | Flight is not a jump flag. Cosmic Hold can schedule additional hits through the status-effect system; the renderer should not own that state. |
| Missions and waves | Mission prerequisites form a graph. Encounters use camera blocks with optional intro waves, enemy-count thresholds, and delays. Default difficulty bands are 1, 2–3 and 4 players, with a custom override. |
| Saves and results | Preserve Marvel's per-stage records, per-hero XP, and Vault unlocks. Completion XP is score plus best combo for each present hero record. Reuse save I/O, not the TMNT save payload. |
| Assets and audio | The atlas, palette, and animation containers share recognizable formats with TMNT. Do not assume serializer layouts match. Marvel-specific FMOD event-to-sample mapping is unverified; the Xbox playback backend is only a reuse candidate. |

## First milestone

Trace one authored retail mission from selection through camera locks, spawn waves, enemy and boss behavior, results, and a cold save reload. Record how to reproduce each observation, what controls it, and what is still unknown. Then integrate against the verified trace, including a normal combat hit and Cosmic Swap. Keep online networking out of the first playable milestone.

## Host validation

From this directory on Linux:

```sh
sh check_host.sh                       # Synthetic C checks only
sh check_host.sh "$MCI_ARCHIVE"         # Also run owned-data checks
```

The owned-data suite requires Python 3, `libarchive.so.13` and a compatible privately owned PC game archive. It uses a private temporary directory and removes generated data on exit. It checks New York's exact normal-wave selection, a controlled first melee hit with repeat suppression, and clean two-slot swap using recovered settings. It also requires missing and intentionally invalid inputs to fail. These are offline contracts, not an Xbox playthrough, an input-latency measurement or proof of disk persistence.

## Xbox link check

With the prepared pinned nxdk at `848bc0e9b4cfbc07905b95acd63d7a08f82f89dc`, working Clang/LLD on PATH, and Python 3, run `NXDK_DIR=/path/to/nxdk bash build_xbox_smoke.sh`. It compiles synthetic test entries, links only original Marvel test objects and the SDK, and validates the XBE format in a private temp directory. The result has no game assets, controls, or TMNT objects. Building it does not launch or boot-test it.

## Xbox encounter fixture

With the same prepared nxdk and Clang/LLD, `bash build_xbox_viewer.sh --encounter` links a fixed-camera input fixture, not a playable mission. Use your own compatible PC archive to generate the separate private sidecars. From this directory, point `XBE_DIR` at the temporary directory printed by the build script:

```sh
umask 077
work=$(mktemp -d)
mkdir "$XBE_DIR/marvel"
python3 recover_combat.py "$MCI_ARCHIVE" > "$work/combat.json"
python3 pack_encounter_sidecars.py "$MCI_ARCHIVE" "$work/combat.json" "$XBE_DIR/marvel" --walk --walk-visuals
python3 recover_stage_backdrop.py "$MCI_ARCHIVE" "$XBE_DIR/marvel/ground.mvg"
```

The encounter package builder needs Pillow in addition to the host runner's dependencies. Keep `default.xbe`, the generated sidecars, and any disc image private. The XBE reads its sidecars from `D:\\marvel` in read-only mode, with no writes to the save volume. The required files are `frames.mvf` and `encounter.mvc`; optional `walk.mvw` and `ground.mvg` supply the authored spawn/walk settings and first New York street crop. When using `--walk-visuals`, keep the matching private `walk_anim.mva` with the expanded sprite pages. Without them, the fixture uses a plain floor and starts within strike range.

The fixture maps **X** to the first basic attack, **LT release** to the clean hero swap, and left/right stick or D-pad to the optional horizontal walk. With `--walk-visuals` it shows the recovered walk-start and loop frames, including Captain America’s shield. This fixture does not recreate the short-tap sprint animation guard. Walking has no world/body collisions, no vertical movement, and no scrolling camera; the enemy is a fixed target. The XBE links and its private disc has been read back byte-for-byte, but DVD reading, display and controller input have not been boot-tested.

## Live Linux input/render check

Use the same privately staged five sidecars as the Xbox encounter fixture above. With Linux SDL2, Clang/LLVM (including `lli`) and the prepared nxdk headers, run:

```sh
SDL_VIDEODRIVER=dummy NXDK_DIR=/path/to/nxdk \
    bash run_host_encounter.sh "$XBE_DIR/marvel" --exercise
```

This runs keyboard events through a 60 Hz C input and rendering loop, compares the SDL readbacks to the live buffers, and checks horizontal motion, a single hit and a release-triggered swap. On Linux with a display, omit `SDL_VIDEODRIVER=dummy` and `--exercise` for a window with Left/Right, X, Tab release, and Esc. The window path is not display-tested here. The offscreen SDL pass is separate from Xbox boot and does not run autonomous enemies.

### First enemy replay

The host suite separately exercises one authored ordinary Bug attack after its slot and token are granted. In the controlled post-drop-in replay it starts at its New York scene anchor, enters its right-close slot, brakes through anticipation, and hits the stationary hero once using the authored strike and hurt boxes. Slot arbitration, attack RNG, world obstacles, drop-in, and hero defenses are not represented by this test.

## Build and data isolation

This directory is outside the Xbox preparation script's recursive source scan. It holds recovery code, offline tests, and reverse-engineering notes; no stock TMNT target includes it. Any later native experiment must use its own staging/build path without changing what the stock TMNT build consumes.

Use a privately supplied retail copy. Do not commit game binaries, assets, saves, decompiled code or IL dumps, BIOS files, captures, or build products. Keep generated data and saves out of TMNT paths. Verify a future commit's path list before pushing.
