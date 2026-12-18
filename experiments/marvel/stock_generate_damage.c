#include "stock_generate_damage.h"
#include <math.h>

bool marvel_stock_generate_damage(MarvelStockAttackIDs *ids, MarvelStockAttackDamageInput a,
                                  MarvelStockTeamAssistDamage get_bonus,void *ctx,
                                  MarvelStockGeneratedDamage *out)
{
    if (!out||!a.owner||!a.attack||!a.type||!isfinite(a.damage)||!isfinite(a.damage_player)||
        (a.owner_kind!=MARVEL_DAMAGE_DIRECT_PLAYER&&a.owner_kind!=MARVEL_DAMAGE_DIRECT_ENEMY))
        return false;
    if (a.damage>0.0f&&a.owner_kind==MARVEL_DAMAGE_DIRECT_PLAYER&&!get_bonus) return false;
    MarvelStockGeneratedDamage d={0};
    if (!marvel_stock_attack_next_id(ids,&d.attack_id)) return false;
    d.owner=a.owner;
    d.owner_properties=a.owner_kind;
    d.face_instigator_on_hit=true;
    d.attack=a.attack;
    d.damage=a.damage;
    if (a.damage_player>0.0f) {
        d.damage_player=a.damage_player;
        d.damage_player_is_present=true;
    }
    /* Only the positive base damage, only for a Player as direct owner.
     * The separately present positive DamagePlayer value is not changed. */
    if (d.damage>0.0f&&a.owner_kind==MARVEL_DAMAGE_DIRECT_PLAYER)
        d.damage+=get_bonus(ctx,d.owner);
    d.can_initiate_grab=a.stats_is_enemy_attack&&a.stats_can_initiate_grab;
    d.properties=a.properties;
    d.reaction=a.reaction;
    if (a.multi_hit_infinite) d.attack_id=UINT32_C(0x80000000);
    d.multi_hit_count=a.multi_hit_count;
    d.multi_hit_delay=a.multi_hit_delay;
    d.multi_hit_boss_only=a.multi_hit_boss_only;
    d.depth=a.depth;
    d.type=a.type;
    d.knockdown=a.knockdown;
    d.can_inflict_slowed=a.type->can_inflict_slowed;
    d.can_inflict_sonic_stagger=(a.type->elemental&UINT32_C(8))!=0;
    d.can_inflict_cosmic_hold=a.type->can_inflict_cosmic_hold;
    d.is_shield_breaker=a.type->is_shield_breaker;
    d.is_knockdown=a.type->does_knockdown;
    if (d.is_knockdown&&a.knockdown) {
        d.knockdown_values=*a.knockdown;
        d.has_knockdown_values=true;
    }
    d.can_be_blocked=a.type->can_be_blocked;
    d.hurt_duration=a.owner_is_iplayer?a.type->hurt_duration:a.type->hurt_duration_from_enemy;
    d.freeze_duration=a.type->freeze_duration;
    d.pushback=a.type->pushback;
    d.can_be_parried=a.type->can_be_parried;
    d.was_hero_swap_attack=false;
    d.used_for_grab_detection=a.used_for_grab_detection;
    d.hide_value=false;
    *out=d;
    return true;
}
