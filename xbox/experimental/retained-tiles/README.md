# Retained logical tiles: passive capture and offline proof

Ordinary cached CPU builds are unchanged. TCR2 captures bounded bursts from
actual engine rendering without controller injection or gameplay changes.
Each part records complete ordered top-target draws, material/UV state,
palette, clear or initial pixels, and raw 400x240 RGBA and D24. Compact
handles are never copied as dense arrays: the verified TD01 dictionary
payload is preserved. A separately bound passive observer must prove each
next present belongs to its ordinary engine frame. Only the final part in
each burst can additionally have an independent external optical hold. Do
not use the capture program for timing. No capture files, binaries, SDK,
or game assets belong in a source archive.

The offline C oracle replays both originals and compares all logical
pixels, then checks every reused or reconstructed tile. It preserves the
original full draw's fixed-point origin/step when clipping, validates
the exact checkpoint prefix, and executes the current ordered suffix
only in the tile being checked. Ambiguous clear and target patterns fail
closed. Scanout planning separately tracks each physical backing and
invalidates content on changed layout, origin, sampling, or failed writes.
The interactive renderer does not use the offline reference implementation.

Synthetic controls passed for packed capture/replay; four tile/band sizes;
valid and stale checkpoint; damaged dictionary and color/depth planes;
different presentation page, origin, and sampling generation. These are
host controls, not live title or performance evidence.

Stage independent source layers with stage-capture.py, then stage-replay.py,
stage-clip.py, and stage-prefix.py. Each is deliberately isolated. The
structural-only ordered-work.py accepts two consecutive accepted TCR2 files.
Its optional --oracle PATH --shape W H runs the exact offline verifier.
25x15 and 16x16 are logical tile pixel sizes. 100x30 and 400x30 are coarse
controls. Geometry-fragment counts over 2,048 pixels do not imply all
additional packed-kernel predicates or an actual speedup. No checkpoint
layout, min-residency, or live stock FPS claim follows.
