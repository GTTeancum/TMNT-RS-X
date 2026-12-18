#ifndef MARVEL_TROOPER_SHIELD_CHARGE_H
#define MARVEL_TROOPER_SHIELD_CHARGE_H

#include <stdbool.h>

typedef struct MarvelTrooperShieldActor MarvelTrooperShieldActor;

typedef enum MarvelTrooperShieldDecision {
    MARVEL_TROOPER_SHIELD_UNAVAILABLE,
    MARVEL_TROOPER_SHIELD_NO,
    MARVEL_TROOPER_SHIELD_YES
} MarvelTrooperShieldDecision;

typedef struct MarvelTrooperShieldChargeOps {
    void *ctx;
    /* Verify actual implementation owner, not matching a class label or
     * shield equipment. Descendants are only admissible if this override
     * and the requisite queried owners are really inherited. */
    bool (*is_bound_trooper_shield)(void *,MarvelTrooperShieldActor *);
    bool (*stop_charging_on_playfield_collision)(void *,MarvelTrooperShieldActor *);
    bool (*body_playfield_hit_x)(void *,MarvelTrooperShieldActor *);
    bool (*body_playfield_hit_y)(void *,MarvelTrooperShieldActor *);
    float (*body_camera_collision_x)(void *,MarvelTrooperShieldActor *);
    bool (*has_authority)(void *,MarvelTrooperShieldActor *);
    bool (*charge_entered_screen)(void *,MarvelTrooperShieldActor *);
    bool (*visible_on_screen)(void *,MarvelTrooperShieldActor *);
    float (*local_timer)(void *,MarvelTrooperShieldActor *);
    /* True only after exact virtual Despawn dispatch as owned by actor.
     * Missing binding must not clear active or mutate native FSM. */
    bool (*despawn)(void *,MarvelTrooperShieldActor *);
} MarvelTrooperShieldChargeOps;

/* Replace only the inherited charge-state collision query for this
 * subtype. UNAVAILABLE is not collision=false and must not opt the actor in. */
MarvelTrooperShieldDecision marvel_trooper_shield_charge_collided(
    const MarvelTrooperShieldChargeOps *,MarvelTrooperShieldActor *);

/* Call only at the end of the original derived Charge Tick, after base
 * StateCharge returned (even if it changed state). No second FSM check,
 * no ctor/exit/PostTick, and no timer decrement here. */
MarvelTrooperShieldDecision marvel_trooper_shield_charge_after_base_tick(
    const MarvelTrooperShieldChargeOps *,MarvelTrooperShieldActor *);

#endif
