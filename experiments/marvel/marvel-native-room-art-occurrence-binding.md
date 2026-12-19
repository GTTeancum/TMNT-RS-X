# Native room art: writer occurrence and one draw owner

Static source comparison. The v5 writer and native draw path are unchanged.

- **Attach identity at actual append.** The Sprite writer appends one row per texture placement even when an image is deduplicated or there are zero visible atlas pieces. The Anim writer appends only after the set gate; accepted Anim ordinals are dense and are not the original input indices. For each successful append retain the actual typed source occurrence and the tagged ordinal of that output table. Sprite, Anim, atlas image, piece, sheet and animation-set ordinals are different namespaces.
- **Verify final layout without inventing identity.** Native serialization emits Sprite and Anim tables in append order. Compare emitted counts, rows, dependencies and ranges against the paired room writer plan before admitting art metadata. Final bytes can corroborate structure, but byte-identical rows cannot recover which authored object originated them. Keep the append evidence from the writer; don't rebuild it from matching paths or coordinates.
- **One gather and draw.** In the existing native gather, resolve the exact tagged row before calculating its visibility. The existing sorted draw consumes the same frame-scoped pose by the original item kind/index, not by sorted position. This doesn't create a second DrawItem, change its queue key, or re-enable a decorative animation suppressed because the linked actor owns its draw. Static texture origin/crop does not stand in for animated frame geometry.
- **Keep coordinate phases separate.** Gather uses the unshifted view; the final draw uses the layer-specific shift. Camera center for parallax is independent of both. Preserve current sort rules and differentiate existing native culling from verified product visibility so a pose patch doesn't accidentally change ordering or draw ownership.

No code, build or test.
