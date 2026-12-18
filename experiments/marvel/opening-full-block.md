# New York opening: solo encounter through camera release

This isolated C experiment extends the earlier wall-fight and two-drop
replays to the end of the first camera-owned block. It does not alter the
TMNT build or implement the rest of the Marvel stage.

- The input normalizer verifies all 14 typed rows, group-member identity and
  order, solo masks, delay, and block ownership. Solo visits rows 0, 1, 2,
  3, 4, 6, 8, 12 and 13. Rows 1 and 3 are noncombat.
- The six foes share one runtime and collision pass, retaining independent
  HP, activation, blocker, and hit identities across fallback timers. Row 8
  adds the small-bounce Bug; its first landing is not entry into combat.
  Row 12 admits the first ground-plane hopper; the half-second fallback can
  admit the second without removing the first. The final row has no timeout.
- Zero HP does not remove a blocker. Actual KO landing and terminal state are
  required. Exhausting the rows marks Done; the camera observes Done separately.
- The final hopper can land its KO outside the old 66-column sample. The
  optional 80-column MVQ3 pack extends only X over validated owner-file collision
  tiles. Missing or unsupported ground fails the replay, rather than being
  interpreted as a floor hit. MVQ1 and MVQ2 remain readable.
- The executable test uses ordinary movement and attack input, not force-kill
  calls. All six need a witnessed fatal combat hit before block exhaustion.
  The NeverUnlock control test leaves the camera owned after exhaustion.

## Reproduce locally with owned files

Generate private files outside the repo. The test uses a controlled 60 Hz
solo/normal attack path, not captured retail RNG or a reference game's timing.

```sh
cd experiments/marvel
python3 -B normalize_opening.py OWNED.7z /tmp/opening-private.json --full-block --ko-corridor
python3 -B replay_opening_runtime.py OWNED.7z /tmp/opening-private.json --full-block --sanitize
python3 -B replay_opening_runtime.py OWNED.7z /tmp/opening-private.json --full-block --never-unlock --sanitize
```

This is evidence for the modeled opening fight, not retail parity. Actual
post-block camera travel, multi-player cohorts, stock enemy RNG, cutscene audio,
the rest of the map, and native Xbox execution are not verified here.

The SDL and NXDK entries use that same full-block runtime. In a private shell
with the pinned NXDK checkout, run:

```sh
SDL_VIDEODRIVER=dummy bash run_opening_live.sh OWNED.7z /tmp/opening-private.json --full-block --auto
bash build_xbox_opening.sh OWNED.7z /tmp/opening-private.json --full-block
```

Linux advances all six foes and verifies actual SDL framebuffer readback at
each step. The diagnostic Xbox image links and the staged files verify after
XISO extraction. Neither completion proves retail accuracy or an Xbox boot.
Keep the staged XBE, art, and collision data private.

For deterministic regression rather than adaptive play, record the exact
mapped controller samples once, then replay them without target selection.
The private tape records checksums, not pixels. The replay compares mapped
input, native state and rendered framebuffer checksums every tick and fails
at the first divergence:

```sh
SDL_VIDEODRIVER=dummy bash run_opening_live.sh OWNED.7z /tmp/opening-private.json --full-block --record-tape /tmp/new-private.mot
SDL_VIDEODRIVER=dummy bash run_opening_live.sh OWNED.7z /tmp/opening-private.json --full-block --replay-tape /tmp/new-private.mot
```

An altered digest and a truncated tape are expected to fail. This proves
single-platform repeatability, not Xbox/Linux floating-point equivalence.
