#ifndef MARVEL_SHOT_STANDALONE_ROOT_H
#define MARVEL_SHOT_STANDALONE_ROOT_H

#include "cooked_stage01_roles.h"

enum { MARVEL_SHOT_ROOT_FIELD_COUNT = 7 + 3 + 88 + 28 };

typedef struct {
    MarvelCookedBytes bytes;   /* trusted owner-selected direct decompressed asset */
    uint64_t asset_identity;
    uint64_t content_generation;
    bool verified_ordinary_cooked_direct_root_source;
} MarvelShotStandaloneSource;

typedef struct {
    uint64_t asset_identity;
    uint64_t content_generation;
    MarvelCookedObjectPrefix common;
    const MarvelCookedRoleField *fields; /* borrowed caller scratch; owns no bytes */
    size_t field_count;
} MarvelShotStandaloneRoot;

typedef enum {
    MARVEL_SHOT_ROOT_UNBOUND = 0,
    MARVEL_SHOT_ROOT_UNSUPPORTED,
    MARVEL_SHOT_ROOT_MALFORMED,
    MARVEL_SHOT_ROOT_READY
} MarvelShotRootStatus;

typedef struct {
    MarvelCookedRoleField *fields;
    size_t n;
} MarvelShotRootStage;

static inline bool marvel_shot_root_stage_field(void *ctx, const MarvelCookedRoleField *f)
{
    MarvelShotRootStage *s = ctx;
    if (!s || !f || f->depth || s->n >= MARVEL_SHOT_ROOT_FIELD_COUNT) return false;
    s->fields[s->n++] = *f;
    return true;
}

/* out unchanged on rejection. Stage scratch must be distinct from input/out
 * and from any previously delivered field view. Its entries are unspecified
 * on rejection; only a READY result establishes a new finished field view. */
static inline MarvelShotRootStatus marvel_shot_standalone_root_read(
    const MarvelShotStandaloneSource *src, MarvelCookedRoleField *scratch,
    size_t scratch_capacity, MarvelShotStandaloneRoot *out)
{
    if (!src || !src->bytes.data || !src->asset_identity || !src->content_generation ||
        !src->verified_ordinary_cooked_direct_root_source || !scratch ||
        scratch_capacity < MARVEL_SHOT_ROOT_FIELD_COUNT || !out)
        return MARVEL_SHOT_ROOT_UNBOUND;
    MarvelCookedReader r = { .bytes = src->bytes }, payload = {0};
    MarvelCookedObjectPrefix a = {0};
    int32_t inclusive_size, children;
    MarvelCookedBytes priority_type;
    if (!marvel_cooked_string(&r, &a.reader_name))
        return MARVEL_SHOT_ROOT_MALFORMED;
    if (!marvel_cooked_string_equals(a.reader_name, "ParisSerializer.ShotProjectileReadWriter") ||
        marvel_cooked_stage01_role_type(a.reader_name) != MARVEL_COOKED_STAGE_SHOT_PROJECTILE)
        return MARVEL_SHOT_ROOT_UNSUPPORTED;
    if (!marvel_cooked_i32(&r, &inclusive_size) || inclusive_size < 4 ||
        !marvel_cooked_read_bytes(&r, (size_t)(inclusive_size - 4), &payload.bytes) ||
        r.at != r.bytes.size)
        return MARVEL_SHOT_ROOT_MALFORMED;

    if (!marvel_cooked_string(&payload, &a.instance_properties) ||
        !marvel_cooked_i32(&payload, &children) || children < 0)
        return MARVEL_SHOT_ROOT_MALFORMED;
    if (a.instance_properties.size || children)
        return MARVEL_SHOT_ROOT_UNSUPPORTED;
    if (!marvel_cooked_guid(&payload, &a.id) || !marvel_cooked_string(&payload, &a.name) ||
        !marvel_cooked_f32(&payload, &a.x) || !marvel_cooked_f32(&payload, &a.y) ||
        !marvel_cooked_f32(&payload, &a.z) || !marvel_cooked_string(&payload, &priority_type) ||
        !marvel_cooked_string_equals(priority_type, "ParisSerializer.RenderPriorityIDReadWriter") ||
        !marvel_cooked_string(&payload, &a.render_priority) ||
        !marvel_cooked_flag(&payload, &a.starts_active))
        return MARVEL_SHOT_ROOT_MALFORMED;
    MarvelShotRootStage stage = { .fields = scratch };
    if (!marvel_cooked_stage01_role_read(&payload, MARVEL_COOKED_STAGE_SHOT_PROJECTILE,
                                         marvel_shot_root_stage_field, &stage) ||
        payload.at != payload.bytes.size || stage.n != MARVEL_SHOT_ROOT_FIELD_COUNT)
        return MARVEL_SHOT_ROOT_MALFORMED;
    *out = (MarvelShotStandaloneRoot){ .asset_identity = src->asset_identity,
        .content_generation = src->content_generation, .common = a,
        .fields = scratch, .field_count = stage.n };
    return MARVEL_SHOT_ROOT_READY;
}
#endif
