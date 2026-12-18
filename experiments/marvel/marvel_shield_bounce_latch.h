#ifndef MARVEL_SHIELD_BOUNCE_LATCH_H
#define MARVEL_SHIELD_BOUNCE_LATCH_H

#include "projectile.h"
#include <stddef.h>
#include <stdint.h>

typedef struct {
    float *last_bounce_timer;
    int32_t *bounce_count;
    SceneObject **target;
    bool *fly_back;
    void *owner_context;
    SceneObject *(*read_actual_owner)(void *owner_context);
    /* Actual FindNextTarget with narrow_cone=false on the live target field. */
    SceneObject *(*find_actual_next_target)(void *owner_context, bool narrow_cone);
} MarvelShieldBounceFields;

static inline bool marvel_shield_after_base_outcome_due(
    bool has_authority_now, bool same_typed_result_is_unaffected, float live_cooldown)
{
    return has_authority_now && !same_typed_result_is_unaffected && live_cooldown <= 0.0f;
}

/* Provider already attests actual Shield and a supported owner/caller.
 * All fields and services belong to the very same live projectile.
 * False leaves untouched and must not be treated as a legitimate no-target. */
static inline bool marvel_shield_apply_admitted_bounce(MarvelShieldBounceFields f)
{
    if (!f.last_bounce_timer || !f.bounce_count || !f.target || !f.fly_back ||
        !f.read_actual_owner || !f.find_actual_next_target)
        return false;

    *f.last_bounce_timer = 0.3f;
    const int32_t previous = *f.bounce_count;
    *f.bounce_count = previous == INT32_MIN ? INT32_MAX : previous - 1;
    if (*f.bounce_count > 0 && f.read_actual_owner(f.owner_context))
        *f.target = f.find_actual_next_target(f.owner_context, false);
    else
        *f.target = NULL;
    *f.fly_back = *f.target == NULL;
    return true;
}

#endif
