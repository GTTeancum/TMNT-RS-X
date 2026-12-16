# Experimental local co-op source

This is an opt-in source proposal for up to four local controllers in Story
and Arcade. It does not change the default build. It is not a release, a
hardware test, or a replacement for the GPU candidate. No binaries, game
assets, recordings, saves, SDK files, or firmware are part of this directory.

Use a fresh, private checkout at `612ff9c213f0e14e4bd9d30999bc412417042059`
(TMN3DS engine pin `8df30cbeaa3f6d7d733ec429f1e96e21a118225c`), or check
the patch against a compatible later source revision. Point `OVERLAY` to
this directory from the private checkout. Do not overlay the live GPU tree.

```sh
(cd "$OVERLAY" && sha256sum -c SHA256SUMS)
git apply --unidiff-zero --check "$OVERLAY/platform.patch"
git apply --unidiff-zero "$OVERLAY/platform.patch"
make -C xbox LOCAL_COOP=1 BUILD="$PWD/coop-build" stage
bash xbox/tools/test-local-coop.sh "$PRIVATE_OWNED_TMN3DS" "$PWD/coop-host-test-model"
```

The patch carries adapter code, the pinned game staging changes, and an
isolated test recipe. The controls use the original player, physics,
collision, revival, authored player-count wave and camera routines.
Independent slot input, four-player wave selection in both modes, a team
wipe, and persistence across rooms are model regression cases. Solo traces
must be byte-identical with the normal path.

This checkpoint includes the passed native-model tests only. The original
app's live menu, HUD and four-controller Stage 1 pass is a separate private
verification and is not claimed by this checkpoint.

This test cannot establish stock Xbox frame time, 64 MiB four-player
loading/transition peaks, or actual XID hotplug behavior. Validate those
on the private co-op candidate before considering a hardware handoff.
The local implementation uses the original authored data, does not add
late join in a running stage, and does not touch System Link or online play.
