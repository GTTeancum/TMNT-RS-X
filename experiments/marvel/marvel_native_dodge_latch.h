#ifndef MARVEL_NATIVE_DODGE_LATCH_H
#define MARVEL_NATIVE_DODGE_LATCH_H

#include "character.h"
#include <math.h>
#include <stdint.h>

typedef struct {
    bool move_landed;
    bool trigger_tackle;
} MarvelNativeDodgeLatch;

typedef enum {
    MARVEL_DODGE_OWNER_UNBOUND = 0,
    MARVEL_DODGE_OWNER_OTHER,
    MARVEL_DODGE_OWNER_DODGE
} MarvelNativeDodgeOwnerState;

typedef enum {
    MARVEL_DODGE_LATCH_UNBOUND = 0,
    MARVEL_DODGE_LATCH_NOT_MARKER,
    MARVEL_DODGE_LATCH_UPDATED,
    MARVEL_DODGE_LATCH_WAIT,
    MARVEL_DODGE_LATCH_TACKLE_READY
} MarvelNativeDodgeResult;

static inline void marvel_native_dodge_enter(MarvelNativeDodgeLatch *owner)
{
    if (owner) *owner = (MarvelNativeDodgeLatch){0};
}

/* Only from actual admitted Player custom message receipt after base.
 * dereference dodge_deceleration only when active semantic Dodge. */
static inline MarvelNativeDodgeResult marvel_native_dodge_landed(
    Character *live_player, MarvelNativeDodgeLatch *owner, MarvelNativeDodgeOwnerState state,
    int32_t custom_type, int32_t signed_reaction, const float *dodge_deceleration)
{
    if (custom_type != 1 || signed_reaction != 5)
        return MARVEL_DODGE_LATCH_NOT_MARKER;
    if (!live_player || live_player->obj.kind != OBJ_PLAYER || !owner ||
        (state != MARVEL_DODGE_OWNER_OTHER && state != MARVEL_DODGE_OWNER_DODGE))
        return MARVEL_DODGE_LATCH_UNBOUND;
    if (state == MARVEL_DODGE_OWNER_DODGE &&
        (!dodge_deceleration || !isfinite(*dodge_deceleration)))
        return MARVEL_DODGE_LATCH_UNBOUND;

    owner->move_landed = true;
    live_player->maxSpeed.x = 0.0f;
    if (state == MARVEL_DODGE_OWNER_DODGE)
        live_player->accel.x = *dodge_deceleration;
    return MARVEL_DODGE_LATCH_UPDATED;
}

/* The actual selected Marvel Player's ShouldAttack and, only if admitted,
 * TryStartAttack(exact authored DodgeTackleAttack, false). Returning false
 * means provider unavailable, not an ordinary gated or unsuccessful input.
 * Keep Player and its latch alive through possible reentrant callbacks. */
typedef bool (*MarvelNativeTryArmDodgeTackle)(void *live_owner, bool *started);

/* Existing Dodge Tick after native input/timer/sprint and fall/jump gates only,
 * before its ordinary finished-to-movement tail; not PostTick/marker receive. */
static inline MarvelNativeDodgeResult marvel_native_dodge_tackle_gate(
    MarvelNativeDodgeLatch *owner, MarvelNativeDodgeOwnerState state,
    MarvelNativeTryArmDodgeTackle try_arm, void *live_owner)
{
    if (!owner || state != MARVEL_DODGE_OWNER_DODGE)
        return MARVEL_DODGE_LATCH_UNBOUND;

    if (!owner->trigger_tackle) {
        bool started = false;
        if (!try_arm || !try_arm(live_owner, &started))
            return MARVEL_DODGE_LATCH_UNBOUND;
        if (started) owner->trigger_tackle = true;
    }
    return owner->move_landed && owner->trigger_tackle ?
        MARVEL_DODGE_LATCH_TACKLE_READY : MARVEL_DODGE_LATCH_WAIT;
}
#endif
