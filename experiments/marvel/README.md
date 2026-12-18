# Marvel Cosmic Invasion: original Xbox investigation

This is a separate Marvel experiment, not a TMNT feature. No build target here yet. Keep TMNT gameplay, build tooling, save format, and release branches unchanged. The working branch is `dot-b/marvel-re`; do not merge this scaffold into a TMNT release.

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

The recovery code is independent of NXDK and is not a playable Xbox build. From this directory on Linux, compile the checks into a temporary directory:

```sh
work=$(mktemp -d)
for module in wave_rules wave_clock story_result; do
  case "$module" in
    wave_rules) test=MARVEL_WAVE_RULES_TEST ;;
    wave_clock) test=MARVEL_WAVE_CLOCK_TEST ;;
    story_result) test=MARVEL_STORY_RESULT_TEST ;;
  esac
  cc -std=c99 -Wall -Wextra -Werror -pedantic -D"$test" "$module.c" -o "$work/$module" || exit 1
  "$work/$module" || exit 1
done
```

With Python 3 and `libarchive.so.13`, point the authored-wave check at your own compatible PC game archive. It compares exact normal-wave order per camera block, including the C authority reset, without launching the game or exporting content:

```sh
cc -std=c99 -shared -fPIC wave_rules.c -o "$work/libwave_rules.so" || exit 1
python3 replay_new_york.py "$MCI_ARCHIVE" "$work/libwave_rules.so"
```

The reference archive yielded 16 blocks, 175 records and 1,784 comparisons. A missing archive or `--inject-mismatch` must return nonzero. Offline selection checks do not prove live spawning, combat, or disk persistence.

## Build and data isolation

This directory is outside the Xbox preparation script's recursive source scan. It holds recovery code, offline tests, and reverse-engineering notes; no stock TMNT target includes it. Any later native experiment must use its own staging/build path without changing what the stock TMNT build consumes.

Use a privately supplied retail copy. Do not commit game binaries, assets, saves, decompiled code or IL dumps, BIOS files, captures, or build products. Keep generated data and saves out of TMNT paths. Verify a future commit's path list before pushing.
