# Detached fixed-function split-round shadow and crop admission

Host-only diagnostics. Never link to Xbox or to the ordinary renderer.
The default source and exactness tests remain untouched. The shadow does
not set device registers, loosen material gates, alter footage or replay
gameplay. It applies separate round-to-nearest terms at actual fractional
normal (straight-alpha) blend operations in already admitted original
ordered TCR2 sequences, leaving all sampling, source alpha tests, D24,
premultiplied and other blend classes untouched. The archived 14 xemu
ramps discriminate this math at seven alpha values, not all possible
values or stock silicon. Outputs remain a mathematical prediction.

Use a freshly built reviewed adaptive host donor:

```
python stage.py <adaptive-host-build> <fresh-output> --geometry-wip <pinned-WIP-git>
<output>/shadow --split-shadow <TCR2-input-file>
<output>/shadow --crop-only <four-consecutive-TCR2-tapes>
```

The crop path reuses reviewed pinned WIP `wcoords`, conservative padded
sample union, real aligned power-of-two dimensions, clamp addressing and
full per-axis rebased-center validation. Content/format identity requires
byte equality, never a naked hash. L4/L8 palette presence and truecolor
binary palette feasibility are required. The per-frame palette bound
uses at most one per color source draw and counts solid conservatively;
it is a cap bound, not how many palettes churn in the live driver.
Reported warm texture reuse credits each old source at most once.
Its cross-file byte identity does NOT attest live pointer generations,
stable leases or hardware sampling. It records page-rounded costs for
unwindowed, accepted minimal policy, best six pressure substitutions and
adjacent two-pinned source mirrors. Treat the latter as occupied before
allocating the next retirable set. Native allocations and guaranteed
physical floors require a future test; no oversubscription of current
retirement or reference observers is implied.

Conservative future qualification: supported full top frame or fully
cached CPU before GPU promotion; one ordered command stream plus GPU
scanout into one of two alternating surfaces; no ordinary readback or
repaint. DMA/PGRAPH completion, sole CRTC owner and allocator evidence
remain mandatory, as does verified external presentation. Archived mixed
backend time does not establish anything about native execution here.
No performance or fidelity policy change is justified by this host tool.
