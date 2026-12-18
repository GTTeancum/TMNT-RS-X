# Continued New York opening, through solo row 6

One native runtime now runs the opening wall Bug KO, the independent passive row-3 event, and first two later drop actors. This is a bounded scene replay using owned authored content; it does not clear the whole camera block.

- The legitimate grounded KO of the wall Bug still admits row 3. Its passive dialogue does not take player control or acquire the camera. Deliberately holding audio readiness until row 4 does not stall wave dispatch. The two cue events use the authored three-second interval and can span later waves; this pass does not play the lines.
- Row 4 activates a separate Bug at its authored position and true Dropin_NoWait sequence. In the no-extra-hit run, its 2.5-second alternate delay admits solo row 6 (skipping the co-op row) without deleting or declaring the older Bug dead. Row 6 activates its own authored Dropin_NoWait actor. Both have distinct HP, collision receipts and hit instances and remain blockers while alive.
- In the controller replay, Spider-Man moved during the passive dialogue and later received a real ordinary hit from each enemy while both were in the scene. Neither enemy was fabricated just for the renderer, and no wave or camera transition is triggered by an image.
- The guarded replay uses an independently decoded authored shield and pins a specific valid reactive RNG draw. It consumes the one attack without changing Bug HP or entering Hurt, and holds Block beyond the single visual frame's duration. A separate exact-threshold draw does not admit the block. The ordinary unblocked replay still takes five confirmed hits, not just five button presses. The pure C decision code also checks preventive timing and shield priority; a full stock RNG/late-Idle route is not integrated here.

## Reproduce privately

```sh
umask 077
scratch=$(mktemp -d)
python3 normalize_opening.py "$MCI_ARCHIVE" "$scratch/opening.json"
ASAN_OPTIONS=detect_leaks=0 python3 replay_opening_runtime.py "$MCI_ARCHIVE" "$scratch/opening.json" --continue-to-row6 --sanitize
ASAN_OPTIONS=detect_leaks=0 python3 replay_opening_runtime.py "$MCI_ARCHIVE" "$scratch/opening.json" --continuation-dual --sanitize
ASAN_OPTIONS=detect_leaks=0 python3 replay_opening_runtime.py "$MCI_ARCHIVE" "$scratch/opening.json" --guard-demo --sanitize
ASAN_OPTIONS=detect_leaks=0 python3 replay_opening_runtime.py "$MCI_ARCHIVE" "$scratch/opening.json" --guard-equal --sanitize
```

The authored-data extractor demands distinct group membership and typed bounded spawn actions, rejects malformed input, and writes only a private JSON. The existing [opening tests](opening-integrated-check.md) remain the reference for missing input, wrong camera, wrong damage, and KO watchdog rejection.

The default SDL/Xbox launch stays on the first fight. The optional SDL continuation uses the same integrated C loop and owned frames, drawing each public actor snapshot in world-depth order. The optional guard run adds the real Block sprite rather than substituting a pose. On a Linux host with SDL2 and pinned SDK headers, run `SDL_VIDEODRIVER=dummy bash run_opening_live.sh "$MCI_ARCHIVE" "$scratch/opening.json" --continuation --auto` for a software-rendered input replay, or use `--guard-demo --auto` for the shield case. The same 546-frame opener is unchanged by changing the painter from the old single actor to the roster. The paced offscreen continuation read back all 776 SDL frames. Both retained enemies contributed visible pixels to the same final composite in 52 frames and each delivered a distinct incoming hit. The image is live fixture state, not staged actor copies.

The NXDK script also accepts `--continuation` or `--guard-demo` as separate build modes. Its private framebuffer/controller build and sidecar readback are not console boot or timing verification. No continuation past row 6, full camera release, final stage fight, retail camera/presentation or sound parity is implied. Generated JSON, pixels, collision files, disc images, saves and firmware stay private.
