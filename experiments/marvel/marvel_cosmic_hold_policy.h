#ifndef MARVEL_COSMIC_HOLD_POLICY_H
#define MARVEL_COSMIC_HOLD_POLICY_H

#include <stdbool.h>
#include <stdint.h>

#define MARVEL_COSMIC_HOLD_PULSE_ID (INT32_MIN + INT32_C(1))

typedef enum MarvelCosmicHoldRoute {
    MARVEL_HOLD_NOT_SELECTED,
    MARVEL_HOLD_VERIFIED_LOCAL,
    MARVEL_HOLD_OTHER
} MarvelCosmicHoldRoute;

typedef enum MarvelCosmicHoldResult {
    MARVEL_HOLD_IGNORED,
    MARVEL_HOLD_UNSUPPORTED,
    MARVEL_HOLD_UNAVAILABLE,
    MARVEL_HOLD_OWNER_ERROR,
    MARVEL_HOLD_ADMISSION_DISPATCHED,
    MARVEL_HOLD_UPDATED,
    MARVEL_HOLD_PULSE_PROCESSED
} MarvelCosmicHoldResult;

/* Owned by the typed victim and retained through synchronous status/direct
 * combat callbacks. This is not presence, a status list or an FX handle. */
typedef struct MarvelCosmicHoldClock {
    float interval_elapsed;
    int32_t additional_hits;
} MarvelCosmicHoldClock;

/* Projection of the actual processed hit, not an independently assembled
 * attack. Null typed values reflect absent source objects, not a missing
 * binder (missing binder must not call the policy as verified). */
typedef struct MarvelCosmicHoldAdmission {
    const void *typed_damage;
    const void *attack_stats;
    const void *resolved_attack_stats_damage_type;
    const char *resolved_cosmic_fx_path;
    bool actual_extended_result;
    bool did_damage;
    bool damage_can_inflict;
    int32_t attack_id;
} MarvelCosmicHoldAdmission;

typedef struct MarvelCosmicHoldOps {
    void *ctx;
    bool (*can_apply)(void *,void *victim,bool *);
    /* Retain path via actual owner; empty source paths never call this. */
    bool (*remember_fx_path)(void *,void *victim,const char *);
    /* Real typed Character status list: append before start callback, merge
     * or refuse with no start as appropriate. true means dispatched, not
     * necessarily inserted. This API intentionally cannot supply duration. */
    bool (*add_indefinite)(void *,void *victim);
    bool (*clone_damage_and_set_residual)(void *,void *victim,const void *actual_damage,void **);
    bool (*clone_residual_type_and_install)(void *,void *residual,void **);
    bool (*set_type_does_knockdown)(void *,void *cloned_type,bool);
    bool (*set_type_freeze_duration)(void *,void *cloned_type,float);
    bool (*set_damage_is_knockdown)(void *,void *residual,bool);
    bool (*set_referenced_attack_shake_duration)(void *,void *residual,float);

    /* Real owned status-list callbacks. Presence and virtual CanUpdate are
     * selected by the caller. Use the actual attached FX/native animation. */
    bool (*start_attached_fx)(void *,void *victim);
    bool (*update_attached_fx)(void *,void *victim);
    bool (*end_attached_fx)(void *,void *victim);
    bool (*clear_animation_offset)(void *,void *victim);
    bool (*reset_animation_color_white)(void *,void *victim);
    bool (*clear_residual)(void *,void *victim);

    bool (*read_is_dead)(void *,void *victim,bool *);
    bool (*read_is_knocked_down)(void *,void *victim,bool *);
    bool (*read_authority)(void *,void *victim,bool *);
    bool (*read_interval)(void *,float *);
    bool (*read_max_additional_hits)(void *,int32_t *);
    /* Only true if actual native providers can honor the managed residual
     * direct-hit/ID semantics, not merely a generic TMNT direct-hit function.
     * Read-only preflight; no public stats. */
    bool (*has_exact_residual_route)(void *,void *victim);
    bool (*get_owned_residual)(void *,void *victim,void **);
    bool (*refresh_residual_attack)(void *,void *residual,bool force_new_id);
    bool (*set_residual_attack_id)(void *,void *residual,int32_t);
    bool (*read_residual_damage)(void *,void *residual,float *);
    bool (*set_residual_damage)(void *,void *residual,float);
    /* Obtain actual current victim origin, then invoke genuine direct damage
     * with it and the passed vulnerability index. Return delivery, not hurt.
     * May synchronously reach death/status removal and invalidate residual. */
    bool (*apply_direct_from_victim)(void *,void *victim,void *residual,int vulnerability_index);
    /* Actual list RemoveStatusEffect, including optional no-op if already
     * removed reentrantly. Never call end again when already absent. */
    bool (*remove_if_present)(void *,void *victim);
} MarvelCosmicHoldOps;

/* Status behavior is invoked only at the actual matching source phases.
 * No caller may select the verified route if the native owner/phase, typed
 * hooks or validity of a nullable input are not established. */
MarvelCosmicHoldResult marvel_cosmic_hold_on_hit(MarvelCosmicHoldRoute,void *victim,
    const MarvelCosmicHoldAdmission *,const MarvelCosmicHoldOps *);
MarvelCosmicHoldResult marvel_cosmic_hold_on_started(MarvelCosmicHoldRoute,void *victim,
    MarvelCosmicHoldClock *,const MarvelCosmicHoldOps *);
MarvelCosmicHoldResult marvel_cosmic_hold_on_update(MarvelCosmicHoldRoute,void *victim,
    MarvelCosmicHoldClock *,float dt,const MarvelCosmicHoldOps *);
MarvelCosmicHoldResult marvel_cosmic_hold_on_ended(MarvelCosmicHoldRoute,void *victim,
    const MarvelCosmicHoldOps *);

#endif
