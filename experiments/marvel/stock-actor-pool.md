# Retail local pooled actor activation

The path pool is selected under the original reentrant lock. A supplied
GUID is searched first, regardless of disposal state or preferred seat.
Otherwise a nonnegative seat restricts candidates by stored pool index
modulo the actual EngineSettings.MaxPlayers. Among disposed candidates the
oldest local disposal timestamp wins; ties retain the first encountered.

The selected row is the actual retained GameObjectData, not a proxy or
a newly numbered actor. With an active Scene, attach the actor, update its
ID only where the request requires, and append that same row via native
Scene.AddGameObject. Then set virtual Disposed false, write InitialPosition
(not Position), set StartActive, clear Creator, and optionally Init and
attach to Scene again. Virtual Reset, PostReset, Load and JustSpawned run in
that order. The virtual Unspawn base writes Active false, Disposed true,
and explicitly detaches from Scene even though base Disposed also detaches.

An exhausted existing pool grows by ceil(float(max)*0.2f), or two if no
registered maximum. Both retry without seat restriction; a missing pool
grows by five and retries through the short overload that drops requested
GUID. Pool creation/authorship, active lock owner, true clock/GUID and
virtual actor functions belong to the supplied native owners; no pooled
actor is invented here. Network/editor variants are out of scope. The C
and original notes were not built or executed.

The native two-hero Story spawner now calls this shared pool path directly,
with both source networking flags off, no requested GUID, constructor
flag true and lane -1. It requires actual IPlayer before assigning index,
seat mapping, SpawnIn and body prediction reset. It no longer has a
second independent lifecycle driver; in particular the third SetScene
belongs only to a previously uninitialized pooled object.
