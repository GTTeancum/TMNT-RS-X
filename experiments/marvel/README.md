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

From this directory on Linux:

```sh
sh check_host.sh                       # Synthetic C checks only
sh check_host.sh "$MCI_ARCHIVE"         # Also run owned-data checks
```

The owned-data suite requires Python 3, `libarchive.so.13` and a compatible privately owned PC game archive. It uses a private temporary directory and removes generated data on exit. It checks New York's exact normal-wave selection, a controlled first melee hit with repeat suppression, and clean two-slot swap using recovered settings. It also requires missing and intentionally invalid inputs to fail. These are offline contracts, not an Xbox playthrough, an input-latency measurement or proof of disk persistence.

## Xbox link check

With the prepared pinned nxdk at `848bc0e9b4cfbc07905b95acd63d7a08f82f89dc`, working Clang/LLD on PATH, and Python 3, run `NXDK_DIR=/path/to/nxdk bash build_xbox_smoke.sh`. It compiles synthetic test entries, links only original Marvel test objects and the SDK, and validates the XBE format in a private temp directory. The result has no game assets, controls, or TMNT objects. Building it does not launch or boot-test it.

## Build and data isolation

This directory is outside the Xbox preparation script's recursive source scan. It holds recovery code, offline tests, and reverse-engineering notes; no stock TMNT target includes it. Any later native experiment must use its own staging/build path without changing what the stock TMNT build consumes.

Use a privately supplied retail copy. Do not commit game binaries, assets, saves, decompiled code or IL dumps, BIOS files, captures, or build products. Keep generated data and saves out of TMNT paths. Verify a future commit's path list before pushing.
