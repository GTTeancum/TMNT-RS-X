#ifndef MARVEL_SCENE_IDENTITY_H
#define MARVEL_SCENE_IDENTITY_H
#include "scene.h"
#include "marvel_scene_participants.h"

typedef struct MarvelSceneIdentitySlot {
    SceneObject *body; /* borrowed from the native Scene object list */
    uint64_t owner_lifetime;
    MarvelSceneIdentity id; /* explicit registration handle, not a pointer or native list offset */
} MarvelSceneIdentitySlot;

typedef struct MarvelSceneIdentityOwner {
    void *ctx;
    const Scene *scene;
    MarvelSceneIdentitySlot *slots;
    size_t capacity;
    /* Monotonic counter retained by product owner across scene recreation.
     * Start zero, never use a reset-cleared per-scene value. */
    uint64_t *serial;
    /* Must use the real allocator/lifecycle registration; never dereference
     * an unproved address when answering whether it is still registered. */
    bool (*read_lifetime)(void *,const Scene *,const SceneObject *,uint64_t *);
} MarvelSceneIdentityOwner;

/* Bind after native object admission, before virtual SpawnIn. The caller
 * zero-initializes slot storage. Failure does not allocate or publish a proxy. */
bool marvel_scene_identity_bind(MarvelSceneIdentityOwner *,SceneObject *,MarvelSceneIdentity *);
bool marvel_scene_identity_resolve(const MarvelSceneIdentityOwner *,MarvelSceneIdentity,SceneObject **);
/* Exact lifetime token protects a newer registration if an old teardown is
 * delivered after address reuse. Only native lifecycle, not seat swap, retires it. */
bool marvel_scene_identity_retire(MarvelSceneIdentityOwner *,SceneObject *,uint64_t owner_lifetime);
#endif
