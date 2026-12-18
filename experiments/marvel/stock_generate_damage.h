#ifndef MARVEL_STOCK_GENERATE_DAMAGE_H
#define MARVEL_STOCK_GENERATE_DAMAGE_H
#include "stock_single_hit_history.h"

typedef struct MarvelStockDamageImpulse { float speed,deceleration; } MarvelStockDamageImpulse;
typedef struct MarvelStockDamageRange { float min,max; } MarvelStockDamageRange;
typedef struct MarvelStockOptionalImpulse { bool has; MarvelStockDamageImpulse value; } MarvelStockOptionalImpulse;
typedef struct MarvelStockKnockdownInput {
    bool thrown;
    MarvelStockDamageImpulse x,z;
    float bounce_factor,vertical_reposition_height;
    MarvelStockOptionalImpulse bounce_x,bounce_z;
} MarvelStockKnockdownInput;
typedef struct MarvelStockDamageTypeInput {
    uint32_t elemental;
    bool can_inflict_slowed,can_inflict_cosmic_hold,is_shield_breaker;
    bool does_knockdown,can_ko,can_be_blocked,can_be_parried;
    float hurt_duration,hurt_duration_from_enemy,freeze_duration;
    MarvelStockDamageImpulse pushback;
} MarvelStockDamageTypeInput;

typedef enum MarvelStockDamageOwnerKind {
    MARVEL_DAMAGE_DIRECT_PLAYER=1,
    MARVEL_DAMAGE_DIRECT_ENEMY=2
} MarvelStockDamageOwnerKind;

typedef struct MarvelStockAttackDamageInput {
    const void *owner,*attack;
    MarvelStockDamageOwnerKind owner_kind;
    bool owner_is_iplayer,stats_is_enemy_attack,stats_can_initiate_grab;
    float damage,damage_player;
    bool multi_hit_infinite,multi_hit_boss_only,used_for_grab_detection;
    int32_t multi_hit_count;
    float multi_hit_delay;
    uint32_t properties,reaction;
    MarvelStockDamageRange depth;
    const MarvelStockDamageTypeInput *type;
    const MarvelStockKnockdownInput *knockdown;
} MarvelStockAttackDamageInput;

typedef struct MarvelStockGeneratedDamage {
    const void *owner,*attack;
    MarvelStockDamageOwnerKind owner_properties;
    uint32_t attack_id,properties,reaction;
    float damage,damage_player;
    bool damage_player_is_present,face_instigator_on_hit,can_initiate_grab;
    int32_t multi_hit_count;
    float multi_hit_delay;
    bool multi_hit_boss_only;
    MarvelStockDamageRange depth;
    const MarvelStockDamageTypeInput *type;
    const MarvelStockKnockdownInput *knockdown;
    bool can_inflict_slowed,can_inflict_cosmic_hold,can_inflict_sonic_stagger,is_shield_breaker;
    bool is_knockdown,has_knockdown_values,can_be_blocked,can_be_parried;
    MarvelStockKnockdownInput knockdown_values;
    float hurt_duration,freeze_duration;
    MarvelStockDamageImpulse pushback;
    bool was_hero_swap_attack,used_for_grab_detection,hide_value;
} MarvelStockGeneratedDamage;

typedef float (*MarvelStockTeamAssistDamage)(void *ctx,const void *owning_player);

/* AttackStats.GenerateDamageInfo -> owner constructor -> DamageInfoEx.Setup
 * for the direct Player/Enemy attack source. Backing resolved type/assets
 * and the original owner/attack stay live; no projectile/other ownership
 * is fabricated. Every construction consumes an ID before any sentinel. */
bool marvel_stock_generate_damage(MarvelStockAttackIDs *, MarvelStockAttackDamageInput,
                                  MarvelStockTeamAssistDamage,void *,
                                  MarvelStockGeneratedDamage *);
#endif
