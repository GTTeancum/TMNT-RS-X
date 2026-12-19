# Marvel room source and static texture pose projection

Static compatibility audit only. No asset is exported or runtime path enabled.

- The authored catalog orders scene occurrences. The retail stage skips empty scene keys and assigns a dense runtime scene number, so retain both authored ordinal and accepted occurrence. Scene loading has separate base-art and Playfield references. An explicit room Playfield is not the base-art Playfield, and a main/base object with the same identity is not two placements. Raw cooked wrappers precede flattening, initialization and mode/difficulty group filtering; they do not directly equal the native gameplay room output.
- The authored texture key comes from the typed placement. Its crop, origin, rotation, flips, priorities and runtime color belong to that placement, not to the texture basename. Marvel snaps the shared texture anchor once with midpoint-even rounding. Atlas pieces must share the same origin and rotation; flip the piece positions within the whole crop plus their UVs, not each piece's pivot. The positive rotation convention is clockwise in screen coordinates. Parallax uses the real camera center. Live tint and alpha are not equivalent to coloring the texture at export.
- TMNT's stage exporter already reads rotation, but the native v5 stage sprite row does not carry it. Existing packing also loses raw crop/full-texture extent information, and static drawing floors pieces separately and uses different visibility and color paths. The existing native rotated primitive is reuse potential, not proof of whole-placement geometry, fractional placement or backend blend parity.
- Reuse the normal stage export, pack, sort and draw path where a verified product projection fits. Keep the transform and placement provenance explicit across the paired room outputs; do not bake angled pixels, guess a pivot, or silently drop unsupported data. Neither the shared stage format nor TMNT defaults were changed.

No code, build or test.
