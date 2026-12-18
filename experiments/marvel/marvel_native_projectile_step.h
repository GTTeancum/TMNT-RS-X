#ifndef MARVEL_NATIVE_PROJECTILE_STEP_H
#define MARVEL_NATIVE_PROJECTILE_STEP_H

#include "character.h"
#include <math.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    MARVEL_PROJECTILE_PLAN_UNBOUND = 0,
    MARVEL_PROJECTILE_PLAN_INVALID,
    MARVEL_PROJECTILE_PLAN_NOT_MARKER,
    MARVEL_PROJECTILE_PLAN_NOT_ADMITTED,
    MARVEL_PROJECTILE_PLAN_READY
} MarvelNativeProjectilePlanResult;

typedef struct {
    bool generic_base_verified; /* real owner virtual branch and source bindings */
    bool authority;             /* verified HasAuthority, not damage authority */
    bool launcher_present;      /* actual nullable source CurrentAttack */
    bool typed_melee_steps_verified;
    const AttackStats *launcher; /* true live current native-bound attack */
    int32_t shot_index, step_count; /* same owned launcher, exact authored count */
    Vec3 actor_position;
    int horizontal_value; /* actual GetHorizontalValue */
    bool facing_right;    /* actual source IsFacingRight */
} MarvelNativeShotOwner;

typedef struct {
    bool present;
    const uint8_t *text; /* already-authoritatively decoded exact UTF-8 name bytes */
    size_t length;       /* not strlen; honor the original nullable anchor */
} MarvelNativeShotAnchor;

typedef struct {
    const AttackStats *attack; /* proven effective ProjectileAttack of this step */
    Vec3 direction, offset;
} MarvelNativeShotStep;

typedef enum {
    MARVEL_SHOT_NAMED_UNBOUND = 0, MARVEL_SHOT_NAMED_ABSENT, MARVEL_SHOT_NAMED_FOUND
} MarvelNativeShotNamedLookup;

typedef struct {
    uint32_t anchor_count;
    Vec2 raw_anchor_zero;
    bool exact_transformed_height_available;
    int32_t transformed_frame_height; /* GetCurrentFrameRect(true).Height */
} MarvelNativeShotAttackFrame;

typedef struct {
    void *ctx;
    bool (*step_at)(void *, const AttackStats *actual_launcher, int32_t source_ordinal,
        MarvelNativeShotStep *out);
    MarvelNativeShotNamedLookup (*owner_named_anchor)(void *, const uint8_t *name,
        size_t name_length, Vec2 *out_raw_point);
    bool (*projectile_attack_frame)(void *, const AttackStats *actual_projectile,
        MarvelNativeShotAttackFrame *out);
} MarvelNativeShotProvider;

typedef struct {
    const AttackStats *launcher, *attack;
    int32_t shot_index, step_ordinal, animation_index;
    Vec3 position, direction;
    Vec2 reverse_wall_xy;
} MarvelNativeShotPlan;

static inline bool marvel_native_shot_finite3(Vec3 p)
{
    return isfinite(p.x) && isfinite(p.y) && isfinite(p.z);
}

/* Pure decision only; no writes to owner or allocator. Provider callbacks
 * are synchronous read-only queries on actual verified resident bindings. */
static inline MarvelNativeProjectilePlanResult marvel_native_plan_attack_shot(
    int32_t custom_type, int32_t signed_reaction,
    const MarvelNativeShotOwner *owner, const MarvelNativeShotAnchor *requested,
    const MarvelNativeShotProvider *provider, MarvelNativeShotPlan *out)
{
    if (custom_type != 1 || signed_reaction != 2)
        return MARVEL_PROJECTILE_PLAN_NOT_MARKER;
    if (!owner || !owner->generic_base_verified)
        return MARVEL_PROJECTILE_PLAN_UNBOUND;
    if (!owner->authority || !owner->launcher_present)
        return MARVEL_PROJECTILE_PLAN_NOT_ADMITTED;
    if (!owner->launcher || !owner->typed_melee_steps_verified)
        return MARVEL_PROJECTILE_PLAN_UNBOUND;
    if (owner->step_count == 0)
        return MARVEL_PROJECTILE_PLAN_NOT_ADMITTED;
    if (owner->step_count < 0 || owner->shot_index < 0 || !out || !requested ||
        (owner->horizontal_value != -1 && owner->horizontal_value != 1) ||
        !marvel_native_shot_finite3(owner->actor_position) ||
        (requested->length && (!requested->present || !requested->text)))
        return MARVEL_PROJECTILE_PLAN_INVALID;

    const int32_t ordinal = owner->shot_index % owner->step_count;
    MarvelNativeShotStep step;
    if (!provider || !provider->step_at ||
        !provider->step_at(provider->ctx, owner->launcher, ordinal, &step) || !step.attack)
        return MARVEL_PROJECTILE_PLAN_UNBOUND;
    if (!marvel_native_shot_finite3(step.direction) || !marvel_native_shot_finite3(step.offset))
        return MARVEL_PROJECTILE_PLAN_INVALID;

    Vec2 anchor = {0.0f, 0.0f};
    if (requested->length) {
        if (!provider->owner_named_anchor)
            return MARVEL_PROJECTILE_PLAN_UNBOUND;
        const MarvelNativeShotNamedLookup found = provider->owner_named_anchor(provider->ctx,
            requested->text, requested->length, &anchor);
        if (found == MARVEL_SHOT_NAMED_ABSENT)
            anchor = (Vec2){0.0f, 0.0f}; /* deliberate source miss, no fallback */
        else if (found != MARVEL_SHOT_NAMED_FOUND)
            return MARVEL_PROJECTILE_PLAN_UNBOUND;
    } else {
        MarvelNativeShotAttackFrame f;
        if (!provider->projectile_attack_frame ||
            !provider->projectile_attack_frame(provider->ctx, step.attack, &f))
            return MARVEL_PROJECTILE_PLAN_UNBOUND;
        if (f.anchor_count)
            anchor = f.raw_anchor_zero;
        else {
            if (!f.exact_transformed_height_available)
                return MARVEL_PROJECTILE_PLAN_UNBOUND;
            /* CLR neg on Int32 is before conv.r4; avoid signed C overflow. */
            const int32_t h = f.transformed_frame_height;
            const float v = (float)(h == INT32_MIN ? INT32_MIN : -h);
            anchor = (Vec2){0.0f * v, 1.0f * v};
        }
    }
    if (!isfinite(anchor.x) || !isfinite(anchor.y))
        return MARVEL_PROJECTILE_PLAN_INVALID;

    const Vec3 p = owner->actor_position;
    const float anchor_x = (float)owner->horizontal_value * anchor.x;
    const Vec3 location = {(p.x + step.offset.x) + anchor_x,
        p.y + step.offset.y, (p.z + step.offset.z) - anchor.y};
    if (!marvel_native_shot_finite3(location)) return MARVEL_PROJECTILE_PLAN_INVALID;
    Vec3 direction = step.direction;
    if (!owner->facing_right) direction.x = -direction.x;

    *out = (MarvelNativeShotPlan){.launcher=owner->launcher, .attack=step.attack,
        .shot_index=owner->shot_index, .step_ordinal=ordinal, .animation_index=0,
        .position=location, .direction=direction, .reverse_wall_xy={-direction.x,-direction.y}};
    return MARVEL_PROJECTILE_PLAN_READY;
}
#endif
