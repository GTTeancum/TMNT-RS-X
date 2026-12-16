# Detached measured retained-render experiment

This opt-in host-only stage does not play, patch, or link the game. It takes
two to four admitted, adjacent private original TCR2 command tapes with one
full clear and one 400×240 target each. The TCR2 files must come with the
owner's separate origin/readback evidence; matching a tape's sealed logical
planes proves renderer behavior against that tape, never its provenance.

Use the reviewed WIP repository object and separately verified legacy
source-only checkpoint inputs:

```
python build-host.py <wip-repo> <checkpoint>/tools/integration/raster-private <fresh-output>
python test-tapes.py <output>/host-replay
<output>/host-replay --measure 25 15 <part1> <part2> [<part3> <part4>]
```

The grid arguments mean logical tile width/height in pixels, not tile
counts. 25×15 and 16×16 are fine variants; 100×30 and 400×30 are
coarse comparison variants, not recommendations. The indexed path's
2,048-sample predicate is confirmed at **actual kernel entry**, rather
than assumed solely from a clipped bounding box. The output benchmark
always charges plan, snapshot copy, raster and real host output-buffer
work. It separately charges the conservative cross-tape identity adapter;
it performs exact byte equality on source materials/data, not current
production per-mutation generations, and its time is a conservative host
proof cost, not a projected native one. Parse/setup and offline equality
are outside measurements for both arms. CSV has raw per-frame thread
CPU readings, not emulator or stock Xbox data.

An unchanged tile retains final color and D24. A dirty tile replays from
a fixed, previously persisted midpoint when the exact ordered prefix
survives; otherwise it clears and refreshes its midpoint. We never choose
the stored prefix using a future frame. D24's conservative bound is part
of the tile snapshot. Phase-aware clipping preserves the original
trace’s quantized nearest sampling. A scanout page can skip a tile only
if that physical page's generation still matches and the entire
layout/sample lifetime is present. Latched XRGB passed a full 640×480
comparison against the pinned baseline conversion. No actual emulator or
hardware scanout occurs. Two-frame sequences can prove prefix reuse but
neither can exercise a previously presented page; at least three
consecutive frames are needed for warm scanout savings. All performance
repetitions begin with cold logical and scanout generations, with
opposed baseline/variant execution order.

Current bounded fixed prototype storage is ~2.20 MB, of which 768,000 B
are the ordinary logical planes and another 768,000 B are checkpoints.
Host diagnostic backing, materials/tapes and double scanout allocations
are separate. Links and tile counts fail shut rather than drop commands.
This is not a native peak-memory estimate; retaining a compact single
texture ID/generation and fitting GPU/CPU ownership would need dedicated
native qualification.

Synthetic regressions include full RGBA and raw D24 on 24 multishape
page swaps, output origin and width changes, old page poisoning,
invalid output, failed paint, shape and stream caps, nonadjacent tapes,
truncation and a byte alteration in either reference plane. In the
single moving indexed-layer test (no safe prefix), fine tiles lost
the packed raster lane altogether. 100×30 retained about 78% of its
68,373 samples in the packed lane and 400×30 retained all of them, but
no tested tiled version beat the packed baseline on that synthetic
case. Never infer a combat slowdown or gain from this control. Captured
original menu/room/actual fight tapes must stay labelled individually.
