#ifndef MARVEL_CAMERA_AUTHORED_PREP_H
#define MARVEL_CAMERA_AUTHORED_PREP_H

#include "cooked_stage01_catalog.h"
#include <math.h>

typedef struct {
    const MarvelStage01TypedCatalog *catalog;
    uint64_t owned_scene_identity;
    uint64_t accepted_catalog_generation;
    bool exact_scene_eof_accepted; /* established by existing owned decode transaction */
} MarvelCameraPrepCatalog;

typedef struct {
    uint64_t owned_scene_identity;
    uint64_t catalog_generation;
    MarvelCookedGuid source_guid;
    MarvelCookedStageType source_role;
} MarvelCameraPrepOrigin;

typedef struct {
    MarvelCameraPrepOrigin origin;
    bool permit_camera_bound_collisions;
    float navigatable_estate_from_bottom;
} MarvelCameraAuthoredBoundsPrep;

typedef struct {
    MarvelCameraPrepOrigin origin;
    int32_t box_x, box_y, box_w, box_h;
    int32_t camera_offset_x, camera_offset_y;
} MarvelActorAuthoredCameraPrep;

static inline bool marvel_camera_prep_guid_known(MarvelCookedGuid id)
{
    for (size_t i = 0; i < sizeof id.identity; ++i)
        if (id.identity[i]) return true;
    return false;
}

static inline const MarvelStage01TypedActor *marvel_camera_prep_row(
    const MarvelCameraPrepCatalog *p, MarvelCookedGuid id)
{
    if (!p || !p->catalog || !p->owned_scene_identity || !p->accepted_catalog_generation ||
        !p->exact_scene_eof_accepted || !marvel_camera_prep_guid_known(id))
        return NULL;
    const MarvelStage01TypedCatalog *c = p->catalog;
    if (c->staged || c->field_count > c->field_capacity) return NULL;
    const MarvelStage01TypedActor *a = marvel_stage01_typed_actor(c, id);
    if (!a || a->is_texture || a->type == MARVEL_COOKED_STAGE_UNSUPPORTED ||
        marvel_cooked_stage01_role_type(a->common.reader_name) != a->type)
        return NULL;
    return a;
}

static inline const MarvelCookedRoleField *marvel_camera_prep_field(
    const MarvelCameraPrepCatalog *p, const MarvelStage01TypedActor *a,
    const char *declaring_owner, const char *name, MarvelCookedRoleValueKind type, size_t width)
{
    const MarvelCookedRoleField *f =
        marvel_stage01_typed_scalar(p->catalog, a, declaring_owner, name);
    return f && f->kind == type && f->width == width ? f : NULL;
}

static inline MarvelCameraPrepOrigin marvel_camera_prep_origin(
    const MarvelCameraPrepCatalog *p, const MarvelStage01TypedActor *a)
{
    return (MarvelCameraPrepOrigin){ p->owned_scene_identity, p->accepted_catalog_generation,
                                     a->common.id, a->type };
}

static inline bool marvel_camera_prep_authored_bounds(
    const MarvelCameraPrepCatalog *p, MarvelCookedGuid id, MarvelCameraAuthoredBoundsPrep *out)
{
    if (!out) return false;
    const MarvelStage01TypedActor *a = marvel_camera_prep_row(p, id);
    if (!a || a->type != MARVEL_COOKED_STAGE_BEATEMUP_CAMERA) return false;
    const MarvelCookedRoleField *permit = marvel_camera_prep_field(
        p, a, "BeatEmUpCamera", "PermitCameraBoundCollisions", MARVEL_ROLE_BOOL, 1);
    const MarvelCookedRoleField *estate = marvel_camera_prep_field(
        p, a, "BeatEmUpCamera", "ScreenYNavigatableEstateFromBottom", MARVEL_ROLE_F32, 1);
    if (!permit || !estate || !isfinite(estate->value.floatv[0])) return false;
    *out = (MarvelCameraAuthoredBoundsPrep){ marvel_camera_prep_origin(p, a),
                                             permit->value.flag, estate->value.floatv[0] };
    return true;
}

static inline bool marvel_camera_prep_actor_offsets(
    const MarvelCameraPrepCatalog *p, MarvelCookedGuid id, MarvelActorAuthoredCameraPrep *out)
{
    if (!out) return false;
    const MarvelStage01TypedActor *a = marvel_camera_prep_row(p, id);
    if (!a) return false;
    const MarvelCookedRoleField *box = marvel_camera_prep_field(
        p, a, "Actor2d", "CollisionBox", MARVEL_ROLE_I32, 4);
    const MarvelCookedRoleField *x = marvel_camera_prep_field(
        p, a, "Actor2d", "CollisionCameraBoundsOffsetHorizontal", MARVEL_ROLE_I32, 1);
    const MarvelCookedRoleField *y = marvel_camera_prep_field(
        p, a, "Actor2d", "CollisionCameraBoundsOffsetVertical", MARVEL_ROLE_I32, 1);
    if (!box || !x || !y) return false;
    *out = (MarvelActorAuthoredCameraPrep){ marvel_camera_prep_origin(p, a),
        box->value.intv[0], box->value.intv[1], box->value.intv[2], box->value.intv[3],
        x->value.intv[0], y->value.intv[0] };
    return true;
}
#endif
