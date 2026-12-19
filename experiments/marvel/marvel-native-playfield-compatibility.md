# Marvel terrain on the native room format

Source comparison only: no build, automated checks, or runtime verification. This note concerns the opt-in Marvel terrain path, not changes to TMNT defaults.

## What can be reused

Use the existing room ownership and the native packed strip format for lossless, in-range height, pit threshold, flags, and raw and flipped collision masks. Strip deduplication does not change the logical row-major order. Use the authored collision scale, not the texture tile size. Do not interpret a missing source plane as a valid zero-filled plane.

For the supported collision tiles, replace the stage-specific lookup with the generic engine mask table at the existing typed preparation callback. Source checks distinguish the initial authored layer ordinal from the retained layer ordinal: the reader's exact asset-key filter applies only to an authored first tile layer, while the runtime uses retained layer zero directly. The preparation path must preserve both ordinals and establish the selected owner, not search for a convenient layer by filename. Raw and flipped masks are independent of tileset pixels and fit the existing plane widths.

## What needs a narrow adaptation

- **Floor height:** Marvel uses different bottom-origin row selection from the native floor query. Bind that query at the existing footprint sampler and keep the native sampler's center/corner ordering and tie behavior. Do not pre-shift the arrays: wall collision accesses the raw destination and predecessor rows directly.
- **Raw flags:** The spawn fallback checks raw coordinate cells separately from floor height. Reuse the raw flag strips and provide that direct lookup only at the consumer. Do not substitute the floor-height query, which can choose a diagonal next row.
- **Bounds and contact:** A source half-tile flag changes the height and, depending on tile effects, the origin of collision bounds. A full-tile sweep with correct masks is not proof of geometry parity. Prior pit state also participates in Marvel's pit gate; it cannot be inferred from the current tile alone.
- **Screen-space height:** This is a distinct source field, not another name for world floor height. The reviewed managed assemblies showed no direct gameplay caller of its accessor; do not add a packed plane solely because the field exists.

Unsupported or unproven shapes and sentinel cases remain outside the enabled route. This does not establish equivalence of the full swept solver, and no default collision or stage format changes are proposed here.

Keep pit contact separate from leaving the scene. Marvel snapshots the previous body result and clears the current flag before collision, then reports pit entry during collision when the sampled gate passes. The later outside-scene notification has different consumers. Do not map both to TMNT’s late visibility pass or treat a cached native collision result as Marvel’s previous-body state.
