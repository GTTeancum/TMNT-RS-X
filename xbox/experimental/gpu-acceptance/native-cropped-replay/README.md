# Corrected proof-only combat renderer candidate

Not an ordinary game build or a release. This isolated correction does not
change the game, renderer default, draw order, logical depth/alpha, hard
encounter's one-step RGB policy or the exact scrolling policy. It does not
alter the old failed proof or infer a pass from logical pixels alone.

## Evidence and guards

1. The old proof omitted the published `TMNX_SINGLE_ARGB` compile flag.
   Without it the code emitted no independent window-clip update, leaving
   the 400×240 PBKit clip when scaling into the 640×480 display page. The
   observed x=0–399, y=48–239 mask matches that missing update. The same
   flag selects the intended ARGB fetch; the visible old upper area
   already matched its RGB within tolerance in xemu, so channel swapping
   is not claimed as the observed failure. The actual target compiler
   now hard-refuses the missing flag for this proof. Preprocess controls
   check eight distinct clip slots and the 640×480 / 400×240 setup/restore.
2. Legacy role files independently reused numeric texture IDs, while the
   guest kept immutable textures resident after retirement. An actual
   conflicting ID on first scroll could not describe the same bytes, so
   the proof stopped before it could draw or flip. Capsule version 2
   assigns one immutable ID per full payload + dimensions + format across
   the entire pair. Hashes shortlist, exact byte equality decides.
   A shared pair tag and physical ISO pin keep incompatible role files
   out; the verifier also rejects a cross-frame/role content alias even
   when the per-texture CRC is valid. Actual identical resident sources
   may survive a role transition without any flush or extra upload.
3. The register can read the new CRTC address before an external swap
   visibly latches it. One old observation matched the prior ticket.
   One further confirmed vblank with unchanged sole owner now precedes
   the independent observer aperture. This is an untimed proof guard,
   not measured speed or proof of external latch. A later independent
   observer must still check two stable genuine displayed swaps.

## Reproduce offline

```sh
python test-canonical.py
python canonical-pair.py <sealed-legacy-combat> <sealed-legacy-scroll> --out <new-private-dir>
python canonical-pair.py <private-v2-combat> <private-v2-scroll>
cc -std=c11 -Wall -Wextra -Werror -fsanitize=undefined verify-capsule.c -lz -lm -o host-capsule-oracle
./host-capsule-oracle <private-v2-combat>
./host-capsule-oracle <private-v2-scroll>
python stage-native.py <pinned-wip-git> <new-private-native-stage>
python check-scanout.py <private-native-stage> <reviewed-shader>
```

The separate link recipe pins exact offscreen PBKit, vertex shader, SDK,
the proof-only async driver and verification inputs. Only intended ticket
and scanout driver COFF change; other normalized object bytes match old.
Use read-only actual XDVDFS verification after linking. Never bundle the
source media/tapes, converted capsules, SDK/third-party build outputs,
objects or executables with this source. Neither exact host software
nor a verified disc produces a native, independently displayed result.
