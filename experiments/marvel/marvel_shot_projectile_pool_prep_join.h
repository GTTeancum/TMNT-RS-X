#ifndef MARVEL_SHOT_PROJECTILE_POOL_PREP_JOIN_H
#define MARVEL_SHOT_PROJECTILE_POOL_PREP_JOIN_H

#include "cooked_scene_read.h"
#include "level_format.h"
#include <string.h>

typedef struct {
    MarvelCookedBytes pool_key, template_locator, actual_template_identity;
    MarvelCookedGuid authored_template_guid; /* never a scene/member GUID */
    bool exact_base_shot_projectile, ordinary_template_pool;
} MarvelShotPoolSource;

typedef struct {
    uint32_t pool_ordinal, first_object, count;
    int32_t explicit_native_projectile_class;
    MarvelCookedBytes pool_key, template_locator, exact_source_identity;
    MarvelCookedGuid template_guid;
} MarvelShotPoolEmission;

/* One independently emitted lineage record per physical member. The caller
 * guarantees tables come from the same accepted output bytes as this evidence. */
typedef struct {
    uint32_t physical_object, physical_projectile;
    MarvelCookedBytes template_locator, exact_source_identity;
    MarvelCookedGuid template_guid;
    bool exact_source_shot_projectile;
} MarvelShotMemberEmission;

typedef enum {
    MARVEL_SHOT_PREP_UNBOUND = 0,
    MARVEL_SHOT_PREP_OUT_OF_SCOPE,
    MARVEL_SHOT_PREP_MISMATCH,
    MARVEL_SHOT_PREP_MATCH
} MarvelShotPrepJoin;

static inline bool marvel_shot_prep_exact(MarvelCookedBytes a, MarvelCookedBytes b)
{
    return a.data && b.data && a.size && a.size == b.size && !memcmp(a.data,b.data,a.size);
}

static inline bool marvel_shot_prep_guid(MarvelCookedGuid authored, MarvelCookedGuid emitted)
{
    static const uint8_t absent[16] = {0};
    return memcmp(authored.identity, absent, sizeof absent) != 0 &&
        memcmp(authored.identity, emitted.identity, sizeof absent) == 0;
}

static inline bool marvel_shot_prep_slot(const char *packed, size_t width,
    MarvelCookedBytes expected)
{
    if (!expected.data || !expected.size || expected.size >= width ||
        memchr(expected.data,0,expected.size))
        return false;
    const char *z = memchr(packed,0,width);
    return z && (size_t)(z-packed) == expected.size && !memcmp(packed,expected.data,expected.size);
}

static inline MarvelShotPrepJoin marvel_shot_projectile_pool_prep_join(
    const MarvelShotPoolSource *authored, const MarvelShotPoolEmission *proof,
    const MarvelShotMemberEmission *members, size_t members_count,
    const LvlPool *pool_rows, size_t pools_count, const LvlObject *object_rows, size_t objects_count,
    const LvlProjectile *projectile_rows, size_t projectiles_count)
{
    static const uint8_t shot_type[] = "ShotProjectile";
    if (!authored || !proof || !members || !pool_rows || !object_rows || !projectile_rows)
        return MARVEL_SHOT_PREP_UNBOUND;
    if (!authored->exact_base_shot_projectile || !authored->ordinary_template_pool)
        return MARVEL_SHOT_PREP_OUT_OF_SCOPE;
    if (!marvel_shot_prep_exact(authored->pool_key,proof->pool_key) ||
        !marvel_shot_prep_exact(authored->template_locator,proof->template_locator) ||
        !marvel_shot_prep_exact(authored->actual_template_identity,proof->exact_source_identity) ||
        !marvel_shot_prep_guid(authored->authored_template_guid,proof->template_guid) ||
        proof->pool_ordinal >= pools_count || !proof->count || proof->count != members_count ||
        proof->first_object > objects_count || proof->count > objects_count-proof->first_object)
        return MARVEL_SHOT_PREP_MISMATCH;

    const LvlPool *p = &pool_rows[proof->pool_ordinal];
    if (p->sceneObject != -1 || p->firstObject < 0 || p->count <= 0 ||
        (uint32_t)p->firstObject != proof->first_object || (uint32_t)p->count != proof->count ||
        !marvel_shot_prep_slot(p->key,sizeof p->key,authored->pool_key))
        return MARVEL_SHOT_PREP_MISMATCH;
    for (size_t i = 0; i < pools_count; ++i) {
        if (i == proof->pool_ordinal) continue;
        const LvlPool *q = &pool_rows[i];
        if (marvel_shot_prep_slot(q->key,sizeof q->key,authored->pool_key))
            return MARVEL_SHOT_PREP_MISMATCH; /* no native first-match ambiguity */
        if (q->firstObject >= 0 && q->count > 0) {
            const uint64_t first = (uint32_t)q->firstObject;
            const uint64_t past = first + (uint32_t)q->count;
            const uint64_t source_past = (uint64_t)proof->first_object + proof->count;
            if (first < source_past && (uint64_t)proof->first_object < past)
                return MARVEL_SHOT_PREP_MISMATCH; /* no overlap/alias with another pool */
        }
    }

    for (size_t i = 0; i < members_count; ++i) {
        const size_t ordinal = (size_t)proof->first_object+i;
        const MarvelShotMemberEmission *m = &members[i];
        const LvlObject *o = &object_rows[ordinal];
        if (m->physical_object != ordinal || !m->exact_source_shot_projectile ||
            !marvel_shot_prep_exact(authored->template_locator,m->template_locator) ||
            !marvel_shot_prep_exact(authored->actual_template_identity,m->exact_source_identity) ||
            !marvel_shot_prep_guid(authored->authored_template_guid,m->template_guid) ||
            !(o->flags & LVL_OBJ_POOLED) || o->kind != LVL_OBJ_PROJECTILE ||
            !marvel_shot_prep_slot(o->type,sizeof o->type,
                (MarvelCookedBytes){shot_type,sizeof shot_type-1}) ||
            o->data < 0 || (uint32_t)o->data != m->physical_projectile ||
            m->physical_projectile >= projectiles_count ||
            (uint64_t)m->physical_projectile != (uint64_t)members[0].physical_projectile+i)
            return MARVEL_SHOT_PREP_MISMATCH;
        const LvlProjectile *proj = &projectile_rows[m->physical_projectile];
        if (proj->isThrowable || proj->projClass != proof->explicit_native_projectile_class)
            return MARVEL_SHOT_PREP_MISMATCH;
    }
    return MARVEL_SHOT_PREP_MATCH;
}
#endif
