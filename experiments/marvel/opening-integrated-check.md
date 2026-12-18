# Integrated native New York opening: controlled solo replay

This is the first authored wall Bug (`_020`), not the later `_001` render fixture. See [opening encounter contract](opening-encounter.md) for the source trace and evidence gaps. The standalone runtime, private-data extractor, and tests are outside all TMNT gameplay and build paths.

## What runs together

The controlled C scene waits for the authored intro's scripted spawn/translation data, lets the camera acquire its opening block, honors the positive wait sampled for the finished intro row, goes through the crowd row, and issues the first wall Bug's spawn event. The wall action uses the ordinary unit-factor displacement path found in the original editor preview and actor physics, then evaluates Land from prior resolved ground contact. Body support is derived from the owner's collision tiles; the preview does not guess a fixed landing coordinate.

A controller tape steers an active Spider-Man against that Bug in the same tick loop. The enemy chooses one admissible neutral Attack1 case with a close slot and no competing token request. Physical positions drive collision boxes after movement; both sides can take damage. The KO path keeps the blocker after HP reaches zero, requires a verified grounded bounce/Down outcome instead of a watchdog timeout, then admits row 3 while the camera remains owned. It does not run the content of row 3 or the remainder of the stage.

## Run in a private Linux workspace

```sh
umask 077
scratch=$(mktemp -d)
python3 normalize_opening.py "$MCI_ARCHIVE" "$scratch/authored.json"
ASAN_OPTIONS=detect_leaks=0 python3 replay_opening_runtime.py "$MCI_ARCHIVE" "$scratch/authored.json" --sanitize
python3 replay_opening_runtime.py "$MCI_ARCHIVE" "$scratch/authored.json" --no-input
python3 replay_opening_runtime.py "$MCI_ARCHIVE" "$scratch/authored.json" --wrong-camera
python3 replay_opening_runtime.py "$MCI_ARCHIVE" "$scratch/authored.json" --enemy-first
```

The deterministic case verifies a genuine enemy hit (150→140 HP), five fresh accepted player hits (100→80→60→40→20→0), blocker retention after lethal damage, grounded KO, and next-row admission with the lock intact. The no-input case leaves the live zero-timeout wall fight blocking; the wrong-camera case does not dispatch the wall trigger. The alternate visitation-order pass tests the same non-tied input path, not a simultaneous collision guarantee. Fault modes `--inject-mismatch`, `--inject-enemy-mismatch`, `--force-ko-watchdog` and missing archive must fail. Leak detection is disabled here because the cloud process is traced; address and undefined-behavior checks remain enabled.

To run the same runtime with SDL and owned pose sprites, set `NXDK_DIR` for installed SDL2 headers and run `bash run_opening_live.sh "$MCI_ARCHIVE" "$scratch/authored.json"`. X is a light tap; arrows or D-pad steer. For a paced offscreen automated check use `SDL_VIDEODRIVER=dummy bash run_opening_live.sh "$MCI_ARCHIVE" "$scratch/authored.json" --auto`. This uses SDL's real event and rendering loop. It draws the controlled opening fight with a fixed authored backdrop and uses Idle poses for moving actors; it is not the moving stock intro, full scene compositor, final HUD or audio.

## Limits

The setup uses a single authored local story lane, a fixed validated floor/wall crop, a conditional camera rectangle and deterministic choice of one ordinary attack. Stock AI randomness, blocking/alternate attacks, exact original world/camera displacement and scheduling, other heroes, continued waves and full retail presentation are not established. Numerical ticks and landing coordinates are native fixture witnesses, not original-game timings. The private integrated Xbox diagnostic links, but it has not booted in XEMU or on hardware.

Do not publish the owner's archive, normalizer output, terrain/art sidecars, builds, saves, firmware or captures. Only original source and behavioral notes belong on the recovery branch.
