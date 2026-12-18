#ifndef MARVEL_NATIVE_PROJECTILE_REUSE_ID_H
#define MARVEL_NATIVE_PROJECTILE_REUSE_ID_H

#include "projectile.h"
#include <stddef.h>
#include <stdint.h>

typedef struct {
    Character *shooter;               /* actual Marvel actor, not seat/roster */
    Projectile *spawned;              /* actual result of this shot */
    const AttackStats *projectile_attack; /* this shot's real effective typed stats */
    const int32_t *live_shot_index;   /* actual owner's AttackShotIndex storage */
    int32_t *last_projectile_damage_id; /* same actor lifetime; 0 is a real value */
} MarvelProjectileReuseView;

typedef enum {
    MARVEL_PROJECTILE_DAMAGE_UNBOUND = 0,
    MARVEL_PROJECTILE_DAMAGE_NONE,
    MARVEL_PROJECTILE_DAMAGE_BORROWED
} MarvelProjectileDamageStatus;

typedef struct {
    void *ctx;
    /* Authentic wall placement setter already completed, exact same live
     * shooter/projectile/metadata identity and per-actor field bindings. */
    bool (*admit_after_position_set)(void *, const MarvelProjectileReuseView *);
    bool (*read_reuse_damage_id)(void *, const AttackStats *effective, bool *out);
    /* True mutable owning object for actual GetAttackBoxDamageInfo(0). */
    MarvelProjectileDamageStatus (*get_box_zero_damage)(void *, Projectile *, DamageInfo **);
} MarvelProjectileReuseProvider;

typedef enum {
    MARVEL_PROJECTILE_REUSE_UNBOUND = 0,
    MARVEL_PROJECTILE_REUSE_NOT_REQUESTED,
    MARVEL_PROJECTILE_REUSE_NO_DAMAGE,
    MARVEL_PROJECTILE_REUSE_CAPTURED,
    MARVEL_PROJECTILE_REUSE_COPIED
} MarvelProjectileReuseResult;

static inline MarvelProjectileReuseResult marvel_native_projectile_reuse_id(
    const MarvelProjectileReuseView *view, const MarvelProjectileReuseProvider *ops)
{
    if (!view || !ops || !view->shooter || !view->spawned || !view->projectile_attack ||
        !view->live_shot_index || !view->last_projectile_damage_id ||
        view->live_shot_index == view->last_projectile_damage_id ||
        !ops->admit_after_position_set || !ops->read_reuse_damage_id ||
        !ops->admit_after_position_set(ops->ctx, view))
        return MARVEL_PROJECTILE_REUSE_UNBOUND;

    bool reuse = false;
    if (!ops->read_reuse_damage_id(ops->ctx, view->projectile_attack, &reuse))
        return MARVEL_PROJECTILE_REUSE_UNBOUND;
    if (!reuse) return MARVEL_PROJECTILE_REUSE_NOT_REQUESTED;
    if (!ops->get_box_zero_damage) return MARVEL_PROJECTILE_REUSE_UNBOUND;

    DamageInfo *damage = NULL;
    const MarvelProjectileDamageStatus result = ops->get_box_zero_damage(
        ops->ctx, view->spawned, &damage);
    if (!ops->admit_after_position_set(ops->ctx, view))
        return MARVEL_PROJECTILE_REUSE_UNBOUND;
    if (result == MARVEL_PROJECTILE_DAMAGE_NONE && !damage)
        return MARVEL_PROJECTILE_REUSE_NO_DAMAGE;
    if (result != MARVEL_PROJECTILE_DAMAGE_BORROWED || !damage ||
        &damage->attackId == view->live_shot_index ||
        &damage->attackId == view->last_projectile_damage_id)
        return MARVEL_PROJECTILE_REUSE_UNBOUND;

    /* Read the live counter after the actual virtual, not a pre-spawn plan
     * snapshot. Preserve source short-circuit on the second property read. */
    if (*view->live_shot_index > 0) {
        bool still_reuse = false;
        if (!ops->read_reuse_damage_id(ops->ctx, view->projectile_attack, &still_reuse) ||
            !ops->admit_after_position_set(ops->ctx, view))
            return MARVEL_PROJECTILE_REUSE_UNBOUND;
        if (still_reuse) {
            damage->attackId = *view->last_projectile_damage_id;
            return MARVEL_PROJECTILE_REUSE_COPIED;
        }
    }
    *view->last_projectile_damage_id = damage->attackId;
    return MARVEL_PROJECTILE_REUSE_CAPTURED;
}
#endif
