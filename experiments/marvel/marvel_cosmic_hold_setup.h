#ifndef MARVEL_COSMIC_HOLD_SETUP_H
#define MARVEL_COSMIC_HOLD_SETUP_H

#include "marvel_cosmic_hold_policy.h"

/* These are existing mutable typed hit owner's hooks, not another hit
 * object or persistent record. Source Setup caller owns one invocation at
 * the copied Cosmic flag site (after resolving and installing the real
 * type); this API neither tracks a Setup invocation nor reconstructs one. */
typedef struct MarvelCosmicHoldSetupOps {
    void *ctx;
    bool (*read_installed_setup_type)(void *,const void *typed_hit,const void **);
    bool (*read_type_can_inflict)(void *,const void *actual_setup_type,bool *);
    bool (*write_stored_hit_flag)(void *,void *typed_hit,bool);
} MarvelCosmicHoldSetupOps;

typedef struct MarvelCosmicHoldStoredFlagOps {
    void *ctx;
    /* Only reads the hit's own stored flag; not DamageType at result time. */
    bool (*read_stored_hit_flag)(void *,const void *typed_hit,bool *);
} MarvelCosmicHoldStoredFlagOps;

/* Call only for actual typed Setup with a source AttackStats object, at the
 * assignment site, not at a type setter, residual clone, or normal result.
 * A genuine Setup with null AttackStats does not reach this site. */
static inline MarvelCosmicHoldResult marvel_cosmic_hold_copy_setup_flag(
    MarvelCosmicHoldRoute route,void *typed_hit,const MarvelCosmicHoldSetupOps *o)
{
    if(route==MARVEL_HOLD_NOT_SELECTED) return MARVEL_HOLD_IGNORED;
    if(route!=MARVEL_HOLD_VERIFIED_LOCAL) return MARVEL_HOLD_UNSUPPORTED;
    if(!typed_hit || !o || !o->read_installed_setup_type ||
        !o->read_type_can_inflict || !o->write_stored_hit_flag)
        return MARVEL_HOLD_UNAVAILABLE;
    const void *type=0;
    bool can_inflict;
    if(!o->read_installed_setup_type(o->ctx,typed_hit,&type))
        return MARVEL_HOLD_OWNER_ERROR;
    if(!type) return MARVEL_HOLD_UNAVAILABLE;
    if(!o->read_type_can_inflict(o->ctx,type,&can_inflict) ||
        !o->write_stored_hit_flag(o->ctx,typed_hit,can_inflict))
        return MARVEL_HOLD_OWNER_ERROR;
    return MARVEL_HOLD_UPDATED;
}

/* Mount only the missing stored-flag input into the existing admission view
 * for this exact result hit. Other result facts and authored FX are not
 * derived here. Invoke after genuine extended/DidDamage/source-attack/type
 * guards pass; no change to output on failure. */
static inline MarvelCosmicHoldResult marvel_cosmic_hold_bind_stored_flag(
    MarvelCosmicHoldRoute route,MarvelCosmicHoldAdmission *hit,
    const MarvelCosmicHoldStoredFlagOps *o)
{
    if(route==MARVEL_HOLD_NOT_SELECTED) return MARVEL_HOLD_IGNORED;
    if(route!=MARVEL_HOLD_VERIFIED_LOCAL) return MARVEL_HOLD_UNSUPPORTED;
    if(!hit) return MARVEL_HOLD_UNAVAILABLE;
    if(!hit->actual_extended_result || !hit->did_damage || !hit->typed_damage ||
        !hit->attack_stats || !hit->resolved_attack_stats_damage_type)
        return MARVEL_HOLD_IGNORED;
    if(!o || !o->read_stored_hit_flag) return MARVEL_HOLD_UNAVAILABLE;
    bool can_inflict;
    if(!o->read_stored_hit_flag(o->ctx,hit->typed_damage,&can_inflict))
        return MARVEL_HOLD_OWNER_ERROR;
    hit->damage_can_inflict=can_inflict;
    return MARVEL_HOLD_UPDATED;
}

#endif
