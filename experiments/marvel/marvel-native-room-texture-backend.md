# Xbox room texture primitive: verified reuse limits

Static code comparison, not a renderer change or pixel equivalence result.

- The current Xbox rotated image submission keeps fractional placement. A nonzero angle takes the general CPU path, using transformed bounds, target clipping, inverse pixel-center mapping and fixed-point texture sampling. The inspected build does not submit this primitive to a GPU renderer. Backend clipping is not the same as room culling. No throughput estimate follows.
- Native scale sign affects both sampling orientation and pivot. It is not a drop-in substitute for the retail placement's UV-only flip with unchanged origin. The sheet UV orientation also carries how data was packed; do not exchange sheet axes to simulate an authored flip. Use the verified effective crop, true whole-image pose and native submission semantics as separate inputs.
- Retail texture batches explicitly select premultiplied AlphaBlend. The default native compositor uses source-alpha factors for both RGB and alpha. At intermediate source alpha the accumulated alpha contribution differs. The native atlas already converts partial-alpha colors to straight form in its existing pipeline; another unconditional conversion is wrong. Its opaque/binary color representation also quantizes RGB, so opaque blend equivalence alone does not imply the packed sample matches.
- A final fully opaque neutral sample can use the same overwrite equation if sampled color, coverage, target and depth behavior match. That doesn't establish equivalence for binary cutouts when filtering creates fractional samples, partial-alpha tinted art, or an authored shader. The existing native white fade is a distinct path, not a generic Marvel tint adapter.
- Keep using existing submission and stage ownership where qualified. No renderer replacement, silent conversion, or blanket enablement.

No code, build or test.
