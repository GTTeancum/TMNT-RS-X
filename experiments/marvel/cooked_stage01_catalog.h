#ifndef MARVEL_COOKED_STAGE01_CATALOG_H
#define MARVEL_COOKED_STAGE01_CATALOG_H
#include "cooked_scene_role_bind.h"

typedef struct MarvelStage01TypedActor {
    MarvelCookedObjectPrefix common;
    MarvelCookedStageType type;
    size_t first_field,field_count;
    MarvelCookedTextureActor texture;
    bool is_texture;
} MarvelStage01TypedActor;
typedef struct MarvelStage01TypedGroup {
    MarvelCookedBytes name;
    size_t first_member,member_count;
    int32_t difficulty,type;
} MarvelStage01TypedGroup;

typedef struct MarvelStage01TypedCatalog {
    MarvelStage01TypedActor *objects;
    size_t object_count,object_capacity;
    MarvelCookedRoleField *fields;
    size_t field_count,field_capacity;
    MarvelStage01TypedGroup *groups;
    size_t group_count,group_capacity;
    MarvelCookedGuid *members;
    size_t member_count,member_capacity;
    bool staged;
    size_t new_group_members;
    MarvelStage01TypedActor stage;
} MarvelStage01TypedCatalog;

/* C storage for the actual typed construction inputs, not live actors.
 * Views into the decompressed owned Scene buffer require it to remain
 * alive. Caller-owned arrays keep this separate from per-frame allocation. */
bool marvel_stage01_typed_catalog_bind(MarvelStage01TypedCatalog *,MarvelCookedSceneOps *);
const MarvelStage01TypedActor *marvel_stage01_typed_actor(const MarvelStage01TypedCatalog *,MarvelCookedGuid);
const MarvelCookedRoleField *marvel_stage01_typed_scalar(const MarvelStage01TypedCatalog *,
                                               const MarvelStage01TypedActor *,const char *owner,const char *name);
#endif
