#ifndef MARVEL_SHOT_EFFECTIVE_POOL_LEASE_H
#define MARVEL_SHOT_EFFECTIVE_POOL_LEASE_H

#include "projectile.h"
#include "scene.h"
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint64_t effective_template_key, source_content_generation;
    uint64_t accepted_level_pack_key, level_generation, scene_generation, member_generation;
    uint32_t pool_ordinal, member_ordinal, object_ordinal, projectile_ordinal;
    bool exact_effective_fixed_normal_shot;
    bool whole_pool_prep_join_verified;
} MarvelShotEffectivePoolLease;

typedef struct {
    /* True Level owner loan of exact accepted immutable sections and real Scene.
     * Provider owns validated blob bounds and lifetimes. No offset finders here. */
    const LvlPool *pools;
    const LvlObject *objects;
    const LvlProjectile *projectiles;
    size_t pool_count, object_count, projectile_count;
    const Scene *scene;
    const Projectile *selected;
    uint64_t effective_template_key, source_content_generation;
    uint64_t accepted_level_pack_key, level_generation, scene_generation, member_generation;
    uint32_t selected_pool_ordinal, selected_member_ordinal, selected_object_ordinal;
    bool exact_selected_effective_lineage; /* selected actor's source, not pool label */
    bool immutable_original_native_member; /* excludes growth/alias or fake row */
    bool stock_choice_verified_before_adoption;
} MarvelShotNativePoolBorrow;

static inline bool marvel_shot_effective_pool_lease_matches(
    const MarvelShotEffectivePoolLease *e, const MarvelShotNativePoolBorrow *b)
{
    if (!e || !b || !e->exact_effective_fixed_normal_shot ||
        !e->whole_pool_prep_join_verified || !b->exact_selected_effective_lineage ||
        !b->immutable_original_native_member || !b->stock_choice_verified_before_adoption ||
        !b->pools || !b->objects || !b->projectiles || !b->scene || !b->selected)
        return false;

    if (!e->effective_template_key || !e->source_content_generation ||
        !e->accepted_level_pack_key || !e->level_generation || !e->scene_generation ||
        !e->member_generation ||
        e->effective_template_key != b->effective_template_key ||
        e->source_content_generation != b->source_content_generation ||
        e->accepted_level_pack_key != b->accepted_level_pack_key ||
        e->level_generation != b->level_generation || e->scene_generation != b->scene_generation ||
        e->member_generation != b->member_generation ||
        e->pool_ordinal != b->selected_pool_ordinal ||
        e->member_ordinal != b->selected_member_ordinal ||
        e->object_ordinal != b->selected_object_ordinal)
        return false;

    if (e->pool_ordinal >= b->pool_count || e->object_ordinal >= b->object_count ||
        e->projectile_ordinal >= b->projectile_count ||
        b->scene->poolCount <= 0 || e->pool_ordinal >= (uint32_t)b->scene->poolCount ||
        e->pool_ordinal >= SCENE_MAX_POOLS)
        return false;
    const LvlPool *row = &b->pools[e->pool_ordinal];
    const ScenePool *pool = &b->scene->pools[e->pool_ordinal];
    if (row->sceneObject != -1 || row->firstObject < 0 || row->count <= 0 ||
        pool->sceneObject != -1 || !pool->objects || pool->key != row->key ||
        pool->count != row->count || e->member_ordinal >= (uint32_t)row->count ||
        (uint64_t)(uint32_t)row->firstObject + e->member_ordinal != e->object_ordinal)
        return false;

    const LvlObject *obj = &b->objects[e->object_ordinal];
    const LvlProjectile *data = &b->projectiles[e->projectile_ordinal];
    const SceneObject *live = &b->selected->c.obj;
    return obj->kind == LVL_OBJ_PROJECTILE && obj->data >= 0 &&
        (uint32_t)obj->data == e->projectile_ordinal && (obj->flags & LVL_OBJ_POOLED) &&
        data->projClass == PROJ_CLASS_BASE && !data->isThrowable &&
        b->selected->data == data && pool->objects[e->member_ordinal] == live &&
        live->kind == OBJ_PROJECTILE && live->pooled && live->disposed && !live->active;
}
#endif
