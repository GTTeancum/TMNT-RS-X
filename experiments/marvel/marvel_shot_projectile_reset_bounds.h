#ifndef MARVEL_SHOT_PROJECTILE_RESET_BOUNDS_H
#define MARVEL_SHOT_PROJECTILE_RESET_BOUNDS_H

#include "projectile.h"
#include "scene.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint64_t verified_asset_identity;
    bool camera, camera_top, camera_bottom;
    bool boundary_x, boundary_y;
} MarvelShotAuthoredBounds;

typedef struct {
    uint64_t actual_asset_identity, actual_body_generation;
    bool verified_real_body_after_base_and_tile_reset;
    bool verified_fixed_normal_exact_shot_class;
} MarvelShotBoundsResetOwner;

/* Private existing projReset slot, NOT a native constructor or materializer.
 * Caller has matched live body generation and attested class using real
 * product provider; source values must all be present on accepted typed row. */
static inline bool marvel_shot_reset_bounds(Projectile *p,
    const MarvelShotAuthoredBounds *src, const MarvelShotBoundsResetOwner *o)
{
    if (!p || !p->data || !src || !o ||
        !o->actual_asset_identity || o->actual_asset_identity != src->verified_asset_identity ||
        !o->actual_body_generation || !o->verified_real_body_after_base_and_tile_reset ||
        !o->verified_fixed_normal_exact_shot_class ||
        p->data->projClass != PROJ_CLASS_BASE || p->data->isThrowable)
        return false;
    Character *c = &p->c;
    if (src->camera) {
        c->collisionMask |= COL_CAMERA;
        c->collideWithCameraTop = src->camera_top;
        c->collideWithCameraBottom = src->camera_bottom;
    } else {
        c->collisionMask &= (uint16_t)~COL_CAMERA;
    }
    c->collideWithBoundaryX = src->boundary_x;
    c->collideWithBoundaryY = src->boundary_y;
    return true;
}
#endif
