#ifndef MARVEL_DIRECT_SHIELD_POLICY_H
#define MARVEL_DIRECT_SHIELD_POLICY_H

#include <stdbool.h>
#include <stdint.h>

typedef enum MarvelDirectShieldRoute {
    MARVEL_DIRECT_SHIELD_NOT_SELECTED,
    /* Positively bound actual ordinary base ApplyAttackDirect path, after
     * real virtual ignore; not a class label, absent cast or generic fallback. */
    MARVEL_DIRECT_SHIELD_VERIFIED_BASE,
    MARVEL_DIRECT_SHIELD_UNBOUND_OR_CUSTOM
} MarvelDirectShieldRoute;

typedef enum MarvelDirectShieldResult {
    MARVEL_DIRECT_SHIELD_IGNORED,
    MARVEL_DIRECT_SHIELD_UNSUPPORTED,
    MARVEL_DIRECT_SHIELD_UNAVAILABLE,
    MARVEL_DIRECT_SHIELD_OWNER_ERROR,
    MARVEL_DIRECT_SHIELD_CONTINUE_NO_SHIELD,
    MARVEL_DIRECT_SHIELD_CONTINUE_PASSED,
    MARVEL_DIRECT_SHIELD_STOP_UNAFFECTED,
    MARVEL_DIRECT_SHIELD_STOP_BLOCKED
} MarvelDirectShieldResult;

typedef struct MarvelDirectShieldOps {
    void *ctx;
    bool (*has_live_body_shield)(void *,void *victim,bool *);
    bool (*is_grab_detection)(void *,const void *typed_damage,bool *);
    bool (*can_be_blocked)(void *,const void *typed_damage,bool *);
    /* Two present indices, not null. Supply actual live DamageInfo.Owner
     * (including actual null) to the virtual observer, not a hit result's
     * resolved credit owner. */
    bool (*can_auto_block)(void *,void *victim,const void *typed_damage,
        int incoming_attack_index,int vulnerability_index,bool *);
    bool (*is_shield_breaker)(void *,const void *typed_damage,bool *);
    /* Read actual virtual ShieldType underlying value; not ShieldSetupType. */
    bool (*read_shield_type)(void *,void *victim,int32_t *);
    bool (*mark_passed)(void *,void *typed_result);
    bool (*register_processed_hit)(void *,void *victim,const void *typed_damage);
    /* Actual block owner after processed-hit registration. Includes
     * WasBlockedBy, virtual block reaction, pending result + local result
     * processing. Must not substitute a pure predicate, a second hit
     * registration, or brand this an attack-result scene broadcast. */
    bool (*block_incoming)(void *,void *victim,void *typed_damage,void *typed_result);
} MarvelDirectShieldOps;

/* Insert inside verified ordinary direct application, after actual typed
 * result/normal creation and before hit history/LastAttacker/hurt. STOPS
 * both return outer Unaffected; BLOCKED already dispatched block effects.
 * CONTINUE resumes the same call/result, never calls ApplyAttackDirect again.
 * Return statuses are not AttackResult codes. No native helpers are bound here. */
MarvelDirectShieldResult marvel_direct_shield_minus_one(MarvelDirectShieldRoute,void *victim,
    void *typed_damage,void *typed_result,int vulnerability_index,const MarvelDirectShieldOps *);

#endif
