# TMNT-RS-X overworld diagnostic

This standalone source patch targets Dot B's PR #1 standard CPU commit
`6b5c7be7e89d6bbf9f1b069cc395645aa601bc85`. It does not stage game assets
or modify a live emulator session.

On a separate clean checkout of that commit, with the pinned nxdk prerequisites:

```bash
git apply --check --whitespace=error /path/to/debug-force-world-map.patch
git apply --whitespace=error /path/to/debug-force-world-map.patch
make -C xbox DEBUG_WORLD_MAP=1 all
```

Use the separately titled **TMNT-RS-X Map Diagnostic** build in
`xbox/build-debug-world-map/disc/default.xbe`, with the normal authorized
runtime controls, audio and private game data. Use a separate disposable HDD;
do not overwrite a working build, disturb a paused guest, or use a saved state
from another build. At the normal title choose Story, New Game, and a hero;
use the ordinary How to Play flow if it appears. Confirm that the authored
world map and HUD appear in the composed display. The diagnostic exits when
the map returns and deliberately ignores stage selection.

The probe takes the normal Story choice after the menus clean up, destroys
the unused intro, and runs the real map with no just-completed episode.
It uses a fresh in-memory Story save and has no Story save read, recovery,
synchronous write or background writer. Do not change unrelated settings.
It is off by default and rejects the optional local-co-op profile.

This only checks that the map itself can load and render. It does not prove
that the party can reach or beat Bebop, that the real post-boss sequence
works, or that any unlock or save was earned. Do not restart or reroute a
paused run to obtain this check.

For the asset-free regression test, use Bash with a host C compiler capable of
ASan/UBSan, and run the included test script against the patched checkout:

```bash
bash tests/check-debug-map.sh /path/to/patched-checkout
```

The host test invokes the real staged Story entry and save code with a map
stub: all three return paths, intro cleanup, entry at no completion, ignored
stage selection and persistence suppression. Xbox build/link was checked;
live map output has not been verified.
