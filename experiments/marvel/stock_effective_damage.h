#ifndef MARVEL_STOCK_EFFECTIVE_DAMAGE_H
#define MARVEL_STOCK_EFFECTIVE_DAMAGE_H
#include <stdbool.h>
#include <stdint.h>

typedef enum MarvelStockEffectiveKind {
    MARVEL_DAMAGE_EFFECT_NORMAL=0,
    MARVEL_DAMAGE_EFFECT_CRITICAL=1,
    MARVEL_DAMAGE_EFFECT_RESISTED=2
} MarvelStockEffectiveKind;

typedef struct MarvelStockDamageNumbers {
    float damage,player_damage_override;
    float normal_player_difficulty_multiplier,critical_multiplier,resist_multiplier;
    uint32_t actual_damage_element,enemy_weakness,enemy_resistance;
    bool target_is_player,target_is_enemy,use_player_damage_override;
    bool target_staggered,target_immune_to_critical;
    bool owner_is_player,owner_teamup_bonus;
} MarvelStockDamageNumbers;

typedef struct MarvelStockEffectiveDamage {
    float damage,raw_damage;
    MarvelStockEffectiveKind kind;
} MarvelStockEffectiveDamage;

/* Source DamageInfoEx.GetEffectiveDamage. Inputs are live generated damage,
 * target/owner records and current GameSettings, not fixed hit magnitudes. */
bool marvel_stock_effective_damage(MarvelStockDamageNumbers a,MarvelStockEffectiveDamage *out);
#endif
