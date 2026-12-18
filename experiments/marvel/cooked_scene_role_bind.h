#ifndef MARVEL_COOKED_SCENE_ROLE_BIND_H
#define MARVEL_COOKED_SCENE_ROLE_BIND_H
#include "cooked_stage01_roles.h"

typedef struct MarvelStage01ObjectSink {
    void *world;
    /* Allocate a staging native object, including the common prefix. A
     * TextureGameObject uses its exact tag and the stage type UNSUPPORTED
     * sentinel here, because it has its own typed reader, not fallback art. */
    bool (*begin)(void *,size_t source_index,const MarvelCookedObjectPrefix *,
                  MarvelCookedStageType,bool is_exact_texture_actor,void **stage);
    bool (*role_field)(void *,void *stage,const MarvelCookedRoleField *);
    bool (*texture_actor)(void *,void *stage,const MarvelCookedTextureActor *);
    bool (*finish)(void *,void *stage);
    void (*discard)(void *,void *stage);
} MarvelStage01ObjectSink;

/* CookedSceneOps.read_native_row implementation; no unsupported type can
 * enter the native registry. Publication/boot occurs only after its typed
 * payload has been consumed. Group callbacks remain separate. */
bool marvel_stage01_read_scene_role(void *,size_t,const MarvelCookedObjectPrefix *,MarvelCookedReader *);
#endif
