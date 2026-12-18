#ifndef MARVEL_SWORD_LOCAL_OUTCOME_H
#define MARVEL_SWORD_LOCAL_OUTCOME_H

#include <stddef.h>

#include "projectile.h"

typedef struct {
    Projectile *projectile;
    const AttackResult *result; /* borrowed real per-Apply result; never retain */
    int attack_box_index, vulnerability_box_index;
} MarvelSwordLocalHit;

/*
 * Actual product providers, absent on TMNT default:
 * - begin admitted the positively sourced Sword dispatch and exact ordinary
 *   ApplyAttackBoxCollision path, and pinned its current native object storage.
 * - after_base_owner has to read projectile->owner NOW and pin that storage
 *   together with projectile through inline callback or return false if no
 *   safe authentic read exists. True + NULL means actual owner was null.
 * - release unwinds any genuine loan even if there is no send. It is not a
 *   mutex spanning the reentrant callback and cannot suppress nested sends.
 */
typedef struct {
    void *loan;
    bool (*after_base_owner)(void *loan, Projectile *projectile, SceneObject **owner);
    void (*release)(void *loan);
    int native_sword_hit_message; /* existing scene dispatch symbolic adapter; never wire 91 */
} MarvelSwordLocalRoute;

static inline void marvel_sword_local_after_base(
    Scene *s, Projectile *p, const AttackResult *r, int attack_box, int vuln_box,
    const MarvelSwordLocalRoute *route)
{
    if (!route || !route->release)
        return;
    SceneObject *owner = NULL;
    if (route->after_base_owner && route->after_base_owner(route->loan, p, &owner) && owner) {
        const MarvelSwordLocalHit payload = { p, r, attack_box, vuln_box };
        /* sceneSendTo alone handles live initialized target and dispatch. */
        sceneSendTo(s, &p->c.obj, owner, route->native_sword_hit_message, &payload);
    }
    route->release(route->loan);
}

/*
 * Receiver is invoked only after player base, for typed local payload and a
 * genuine caller-owned slot. All references are positively pinned by caller
 * for this synchronous call. authored_duration points at the exact owner
 * value, not settings fallback/default. No timer update and no render.
 */
static inline bool marvel_sword_observe_retained_ref(
    const MarvelSwordLocalHit *event, Projectile **retained, Vec3 *hit_position,
    float *follow_up_timer, const float *authored_duration)
{
    if (!event || !event->projectile || !retained || !hit_position ||
        !follow_up_timer || !authored_duration || *retained != event->projectile)
        return false;
    *hit_position = (*retained)->c.obj.pos;
    *retained = NULL;
    *follow_up_timer = *authored_duration;
    return true;
}

#endif
