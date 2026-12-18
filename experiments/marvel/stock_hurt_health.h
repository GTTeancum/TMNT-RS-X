#ifndef MARVEL_STOCK_HURT_HEALTH_H
#define MARVEL_STOCK_HURT_HEALTH_H
#include "stock_effective_damage.h"

/* One native HealthStat (ordinary Bug) or PlayerHealthStat (hero's slot).
 * This is the synchronous numeric/state segment, not the attack response
 * FSM. Live caller still owns combo, KO reward, message, energy and rumble. */
typedef struct MarvelStockHurtHealth {
    int32_t hp,min_hp,max_hp;
    bool player_health_slot,stage_is_prologue;
    int32_t hp_to_recover;
    float recovery_delay;
    bool can_be_hurt,is_invulnerable,invulnerable_on_hurt;
    float invulnerability_duration,invulnerability_remaining,blink_elapsed;
    int32_t reinforced_hp,reinforced_max_hp;
    int32_t repair_damage_counter,repair_damage_threshold;
    float repair_elapsed;
} MarvelStockHurtHealth;

typedef struct MarvelStockHurtIngress {
    MarvelStockDamageNumbers numbers;
    bool has_armor_no_ko,current_attack_effect_is_3,can_be_armored;
    bool insta_kill_vulnerability;
} MarvelStockHurtIngress;

typedef struct MarvelStockHurtPrepared {
    MarvelStockDamageNumbers numbers;
    MarvelStockEffectiveDamage original_effective_damage;
    bool hide_attack_result_value;
} MarvelStockHurtPrepared;

typedef struct MarvelStockHurtHealthOutcome {
    bool accepted;
    bool had_reinforcement,reinforcement_is_now_zero,alive_before,dead_after;
    int32_t old_hp,hp_lost;
} MarvelStockHurtHealthOutcome;

/* Character.InternalHurt through local damage preparation, before its
 * virtual Hurt dispatch. Local clone changes the potential damage input;
 * the original AttackResult.DamageInfoEx receives only HideValue. */
bool marvel_stock_hurt_prepare(const MarvelStockHurtHealth *,
                               MarvelStockHurtIngress,MarvelStockHurtPrepared *);

/* Base DamageInfoEx (CanForceImmediateDamage == false). Applies the stock
 * numeric Character.Hurt overloads and normal PlayerHealthStat setter.
 * Caller must run the appropriate outer virtual branch/hooks in source
 * order (notably Player.Hurt integer early gate and direct energy drain). */
bool marvel_stock_hurt_health(MarvelStockHurtHealth *,const MarvelStockHurtPrepared *,
                              uint32_t damage_properties,MarvelStockHurtHealthOutcome *);
#endif
