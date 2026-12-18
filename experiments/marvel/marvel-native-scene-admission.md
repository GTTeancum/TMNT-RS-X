# First optional native integration seam: object versus seat admission

The source-only patch in this directory is generated against the same native
Scene source tree as pinned TMNT-RS-X main f9c48820. It is **not applied**.
One existing scene registration function still owns object ordering, collision
cache invalidation, initial audibility and pre-start level retention. Existing
TMNT sceneAdd always requests the exact legacy seat view and behaves as before.

The optional sceneAddBodyOnly entry point changes only automatic insertion into
the flat Scene.players compatibility array, and reports existing object
capacity failure. A later product-specific native allocator can call it for
the actual two hero objects without counting the reserve as another player.
After admission, Marvel's existing fixed participant binder publishes the
actual PlayerIndex/list entry before native SpawnIn. Do not append an object
that has already been admitted, retrofit this to an already registered
legacy Player, or enable a product actor before the data and state bindings
are available. This patch does not yet change playerInit, the retired
room/scene owner, tests, or the build.
