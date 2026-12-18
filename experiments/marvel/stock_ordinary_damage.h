#ifndef MARVEL_STOCK_ORDINARY_DAMAGE_H
#define MARVEL_STOCK_ORDINARY_DAMAGE_H
#include <stdbool.h>
#include <stdint.h>
#include "stock_shield_contacts.h"

typedef enum MarvelStockDamageResult {
    MARVEL_DAMAGE_UNSUPPORTED, MARVEL_DAMAGE_UNAFFECTED, MARVEL_DAMAGE_RESOLVED
} MarvelStockDamageResult;

typedef struct MarvelStockOrdinaryDamage {
    bool confirmed_local_extended_single_melee;
    bool forbidden_grab_or_projectile;
    bool can_be_parried,can_be_blocked;
    unsigned current_damage_properties;
    unsigned struck_vulnerability_index;
} MarvelStockOrdinaryDamage;

typedef struct MarvelStockOrdinaryDamageOps {
    bool (*set_direct_flag_false)(void *);
    bool (*should_ignore_live_attack)(void *,bool *);
    bool (*read_live_hurtbox)(void *,unsigned);
    bool (*prepare_live_attack_result)(void *);
    bool (*set_last_attacker)(void *);
    bool (*valid_parry_box)(void *,unsigned,bool *);
    bool (*successful_parry)(void *,bool *);
    bool (*valid_shield_box)(void *,unsigned,bool *);
    bool (*successful_block)(void *,bool *);
    bool (*shield_result)(void *,unsigned,MarvelStockShieldAction *);
    bool (*mark_hit_processed)(void *);
    bool (*apply_parry)(void *);
    bool (*apply_block)(void *);
    bool (*mark_shield_passthrough)(void *);
    bool (*effective_damage)(void *,float *);
    bool (*current_attack_invincible)(void *,bool *);
    bool (*register_real_damage_hit)(void *);
    bool (*instant_ko_box)(void *,unsigned,bool *);
    bool (*internal_hurt)(void *,bool);
} MarvelStockOrdinaryDamageOps;

/* Local single-hit Character.ApplyAttack callback order for the authored
 * ordinary heroes/Bugs. Actual damage flags, attack result, effective
 * damage stats and hurt logic remain live. Unsafe or nonmatching inputs
 * do not substitute guessed effects. The caller invokes OnAttackOutcome
 * afterward with the actual result. */
MarvelStockDamageResult marvel_stock_ordinary_damage(const MarvelStockOrdinaryDamageOps *o,
                                                       void *ctx,MarvelStockOrdinaryDamage a);
#endif
