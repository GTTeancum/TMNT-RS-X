#include "stock_hurt_health.h"
#include <math.h>

static int32_t signed_bits(uint32_t bits)
{
    return bits<=INT32_MAX?(int32_t)bits:
           INT32_MIN+(int32_t)(bits-UINT32_C(0x80000000));
}

static int32_t minus_i4(int32_t a,int32_t b)
{
    return signed_bits((uint32_t)a-(uint32_t)b);
}

static int32_t plus_i4(int32_t a,int32_t b)
{
    return signed_bits((uint32_t)a+(uint32_t)b);
}

static int32_t clamp_i4(int32_t value,int32_t lo,int32_t hi)
{
    if (hi<lo) hi=lo;
    if (value<lo) return lo;
    return value>hi?hi:value;
}

static void replace_damage(MarvelStockDamageNumbers *numbers,int32_t hp)
{
    if (numbers->target_is_player) {
        numbers->use_player_damage_override=true;
        numbers->player_damage_override=(float)hp;
    } else {
        numbers->damage=(float)hp;
    }
}

bool marvel_stock_hurt_prepare(const MarvelStockHurtHealth *h,
                               MarvelStockHurtIngress hit,MarvelStockHurtPrepared *out)
{
    MarvelStockHurtPrepared p={0};
    if (!h || !out || !marvel_stock_effective_damage(hit.numbers,&p.original_effective_damage))
        return false;
    p.numbers=hit.numbers;
    if ((hit.has_armor_no_ko||hit.current_attack_effect_is_3) && hit.can_be_armored &&
        (float)h->hp<=p.original_effective_damage.damage) {
        replace_damage(&p.numbers,minus_i4(h->hp,1));
    } else if (hit.insta_kill_vulnerability) {
        replace_damage(&p.numbers,h->hp);
        p.hide_attack_result_value=true;
    }
    *out=p;
    return true;
}

bool marvel_stock_hurt_health(MarvelStockHurtHealth *h,const MarvelStockHurtPrepared *p,
                              uint32_t damage_properties,MarvelStockHurtHealthOutcome *out)
{
    MarvelStockEffectiveDamage actual;
    if (!h || !p || !out || h->reinforced_max_hp<0 ||
        !marvel_stock_effective_damage(p->numbers,&actual))
        return false;
    if (h->player_health_slot&&!p->numbers.target_is_player) return false;
    const int32_t hp_floor=(h->player_health_slot&&h->stage_is_prologue)?1:h->min_hp;
    if (!isfinite(actual.damage) ||
        actual.damage<-2147483648.0f || actual.damage>=2147483648.0f)
        return false;
    MarvelStockHurtHealthOutcome r={0};
    r.old_hp=h->hp;
    r.alive_before=h->hp>0;
    r.had_reinforcement=h->reinforced_max_hp>0&&h->reinforced_hp>0;
    /* Character.Hurt(DamageInfoEx) truncates toward zero before testing
     * the no-immediate-damage bit. Reinforcement intercepts even zero.
     * It runs before virtual Hurt(int), including its invulnerability gate. */
    int32_t amount=(int32_t)actual.damage;
    if (damage_properties&UINT32_C(4)) amount=0;
    if (r.had_reinforcement) {
        const int32_t reduction=amount<=0?0:(amount<h->reinforced_hp?amount:h->reinforced_hp);
        h->reinforced_hp=clamp_i4(minus_i4(h->reinforced_hp,reduction),0,h->reinforced_max_hp);
        h->repair_elapsed=0.0f;
        amount=0;
    }
    if (!h->is_invulnerable&&h->can_be_hurt) {
        h->hp=clamp_i4(minus_i4(h->hp,amount),hp_floor,h->max_hp);
        if (h->hp>0&&h->invulnerable_on_hurt) {
            h->is_invulnerable=true;
            h->invulnerability_remaining=h->invulnerability_duration;
            h->blink_elapsed=0.0f;
        }
        if (h->reinforced_max_hp>0&&h->repair_damage_threshold>0&&amount>0) {
            h->repair_damage_counter=plus_i4(h->repair_damage_counter,amount);
            if (h->repair_damage_counter>=h->repair_damage_threshold) {
                h->reinforced_hp=clamp_i4(plus_i4(h->reinforced_hp,h->reinforced_max_hp),0,h->reinforced_max_hp);
                h->repair_damage_counter=0;
                h->repair_elapsed=0.0f;
            }
        }
        if (h->player_health_slot&&h->hp_to_recover!=r.old_hp) {
            h->hp_to_recover=r.old_hp;
            h->recovery_delay=0.0f;
        }
        r.accepted=true;
        r.hp_lost=minus_i4(r.old_hp,h->hp);
    }
    r.dead_after=h->hp<=0;
    r.reinforcement_is_now_zero=r.had_reinforcement&&h->reinforced_max_hp>0&&h->reinforced_hp==0;
    *out=r;
    return true;
}
