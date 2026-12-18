#include "stock_ordinary_damage.h"
#include <limits.h>
#include <math.h>

#define NEED0(fn) do { if (!o->fn || !o->fn(ctx)) return MARVEL_DAMAGE_UNSUPPORTED; } while (0)
#define NEED(fn,...) do { if (!o->fn || !o->fn(ctx,__VA_ARGS__)) return MARVEL_DAMAGE_UNSUPPORTED; } while (0)

MarvelStockDamageResult marvel_stock_ordinary_damage(const MarvelStockOrdinaryDamageOps *o,
                                                       void *ctx,MarvelStockOrdinaryDamage a)
{
    if (!o || !a.confirmed_local_extended_single_melee || a.forbidden_grab_or_projectile)
        return MARVEL_DAMAGE_UNSUPPORTED;
    bool yes=false,ready=false;
    NEED0(set_direct_flag_false);
    NEED(should_ignore_live_attack,&yes);
    if (yes) return MARVEL_DAMAGE_UNAFFECTED;

    NEED(read_live_hurtbox,a.struck_vulnerability_index);
    NEED0(prepare_live_attack_result);
    NEED0(set_last_attacker);
    if (a.can_be_parried) {
        NEED(valid_parry_box,a.struck_vulnerability_index,&yes);
        if (yes) {
            NEED(successful_parry,&ready);
            if (ready) {
                NEED0(mark_hit_processed);
                NEED0(apply_parry);
                return MARVEL_DAMAGE_RESOLVED;
            }
        }
    }
    if (a.can_be_blocked) {
        NEED(valid_shield_box,a.struck_vulnerability_index,&yes);
        if (yes) {
            NEED(successful_block,&ready);
            if (ready) {
                NEED0(mark_hit_processed);
                NEED0(apply_block);
                return MARVEL_DAMAGE_RESOLVED;
            }
        }
    }
    NEED(valid_shield_box,a.struck_vulnerability_index,&yes);
    if (yes) {
        MarvelStockShieldAction act;
        NEED(shield_result,a.struck_vulnerability_index,&act);
        if (act==MARVEL_SHIELD_NOT_HANDLED) return MARVEL_DAMAGE_UNAFFECTED;
        if (act==MARVEL_SHIELD_CONSUME_AND_BLOCK) {
            NEED0(mark_hit_processed);
            NEED0(apply_block);
            return MARVEL_DAMAGE_RESOLVED;
        }
        if (act!=MARVEL_SHIELD_PASS_THROUGH) return MARVEL_DAMAGE_UNSUPPORTED;
        NEED0(mark_shield_passthrough);
    }
    NEED0(mark_hit_processed);
    float damage;
    NEED(effective_damage,&damage);
    if (!isfinite(damage) || (double)damage>INT_MAX || (double)damage<INT_MIN)
        return MARVEL_DAMAGE_UNSUPPORTED;
    const bool eligible=((int)damage>0 && !(a.current_damage_properties&2u)) ||
                         (a.current_damage_properties&1u);
    bool invincible;
    NEED(current_attack_invincible,&invincible);
    if (!eligible || invincible) return MARVEL_DAMAGE_RESOLVED;
    NEED(effective_damage,&damage);
    if (damage>0.0f)
        NEED0(register_real_damage_hit);
    bool is_ko_box;
    NEED(instant_ko_box,a.struck_vulnerability_index,&is_ko_box);
    NEED(internal_hurt,is_ko_box);
    return MARVEL_DAMAGE_RESOLVED;
}
#undef NEED
#undef NEED0
