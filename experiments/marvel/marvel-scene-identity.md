# Borrowed native body identity for Marvel-only bindings

TMNT's native Scene owns and reindexes its pointer array, so a live
SceneObject.index or an address reused by a pool is not a durable product
handle. Partner, spawn and event policies already accept native opaque
64-bit handles. This adapter makes that boundary explicit without changing
TMNT Scene or creating another actor owner/registry for scheduling.

The exact native pool/allocator/content binder supplies each observed
body's nonzero lifetime witness. It registers only after the same body
appears in the existing Scene.objects list; product seat registration
and virtual SpawnIn follow. The opaque handle combines a monotonic generation with the adapter
slot (not the engine list index), giving constant-time native lookup. It is never a cast of the pointer or a replacement for the
authored GUID. Lookups require still-admitted pointer identity and the
same true lifetime; bind/retire fail on unexpected reuse. Leaving a seat,
swapping, or raw deactivation is not actor retirement.

The allocator must retain its counter across scene lifetimes, drive
register/retire at actual native boundaries, and supply the real lifetime
callback. No default token, synthetic handle for unknown objects, native
scene changes, compilation, or testing.
