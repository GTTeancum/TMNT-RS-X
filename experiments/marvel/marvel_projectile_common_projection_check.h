#ifndef MARVEL_PROJECTILE_COMMON_PROJECTION_CHECK_H
#define MARVEL_PROJECTILE_COMMON_PROJECTION_CHECK_H
#include "level_format.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    /* Obtained only from the actual independently accepted typed reader. */
    Rect collision_box;
    Range vulnerability_depth, bounce_count;
    float arming_delay;
    int32_t custom_attack_target, auto_scroll_starting_type;
    bool face_right, activate_damage_on_death, activate_damage_on_post_death;
    bool nullify_damage_on_death, can_collide_with_tiles;
    bool hit_wall_x, hit_wall_y, hit_wall_z;
} MarvelProjectileOwnedCommonFacts;

static inline bool marvel_projectile_common_f32_equal(const float *authored, const float *native)
{
    /* Do not drop signed-zero/float representation at projection boundary. */
    return memcmp(authored, native, sizeof(*native)) == 0;
}

static inline bool marvel_projectile_common_fields_match(
    const MarvelProjectileOwnedCommonFacts *s, const LvlProjectile *n)
{
    if (!s || !n || s->custom_attack_target < 0 || s->custom_attack_target > 3 ||
        s->auto_scroll_starting_type < 0 || s->auto_scroll_starting_type > 2)
        return false;
    return s->collision_box.x == n->collisionBox.x && s->collision_box.y == n->collisionBox.y &&
        s->collision_box.w == n->collisionBox.w && s->collision_box.h == n->collisionBox.h &&
        marvel_projectile_common_f32_equal(&s->vulnerability_depth.min, &n->vulnerabilityBoxDepth.min) &&
        marvel_projectile_common_f32_equal(&s->vulnerability_depth.max, &n->vulnerabilityBoxDepth.max) &&
        marvel_projectile_common_f32_equal(&s->bounce_count.min, &n->bounceCount.min) &&
        marvel_projectile_common_f32_equal(&s->bounce_count.max, &n->bounceCount.max) &&
        marvel_projectile_common_f32_equal(&s->arming_delay, &n->armingDelay) &&
        s->custom_attack_target == n->customAttackTarget &&
        s->auto_scroll_starting_type == n->autoScrollType &&
        n->faceRightOnStart == (int32_t)s->face_right &&
        n->activateDamageOnDeath == (int32_t)s->activate_damage_on_death &&
        n->activateDamageOnPostDeath == (int32_t)s->activate_damage_on_post_death &&
        n->nullifyDamageOnDeath == (int32_t)s->nullify_damage_on_death &&
        n->canCollideWithTiles == (int32_t)s->can_collide_with_tiles &&
        n->canHitWallOnX == (int32_t)s->hit_wall_x &&
        n->canHitWallOnY == (int32_t)s->hit_wall_y &&
        n->canHitWallOnZ == (int32_t)s->hit_wall_z;
}
#endif
