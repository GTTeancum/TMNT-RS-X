#include "stock_hurt_virtual.h"

static int32_t wrap_sub(int32_t a,int32_t b)
{
    const uint32_t bits=(uint32_t)a-(uint32_t)b;
    return bits<=INT32_MAX?(int32_t)bits:
           INT32_MIN+(int32_t)(bits-UINT32_C(0x80000000));
}

static void finish_after_virtual(const MarvelStockHurtHealth *h,MarvelStockHurtHealthOutcome *out)
{
    if (out->accepted) out->hp_lost=wrap_sub(out->old_hp,h->hp);
    out->dead_after=h->hp<=0;
    out->reinforcement_is_now_zero=out->had_reinforcement&&h->reinforced_max_hp>0&&h->reinforced_hp==0;
}

bool marvel_stock_player_hurt(MarvelStockHurtHealth *h, const MarvelStockHurtPrepared *p,
                               uint32_t properties,const MarvelStockPlayerHurtOps *o,
                               MarvelStockHurtHealthOutcome *out)
{
    if (!h || !p || !out || !o || !p->numbers.target_is_player || !h->player_health_slot)
        return false;
    if (o->has_authority&&o->invulnerable_cheat) {
        *out=(MarvelStockHurtHealthOutcome){.old_hp=h->hp,.alive_before=h->hp>0,.dead_after=h->hp<=0};
        return true;
    }
    if (!o->read_energy||!o->set_energy_slot||!o->set_combo_points||
        !o->write_combo_packet_21_flag_8||!o->is_in_knockdown||!o->has_controller||!o->rumble)
        return false;
    if (!marvel_stock_hurt_health(h,p,properties,out)) return false;

    /* The extended attack drain precedes the accepted-hit branch. A
     * rejection by DamageTaker does not cancel this Player.Hurt side effect.
     * set_energy_slot is the stock Player.Energy setter with live max. */
    o->set_energy_slot(o->ctx,wrap_sub(o->read_energy(o->ctx),o->attack_energy_drain));
    if (out->accepted) {
        o->set_combo_points(o->ctx,0);
        o->write_combo_packet_21_flag_8(o->ctx);
        const bool hard_rumble=o->is_in_knockdown(o->ctx)||h->hp<=0;
        if (o->has_controller(o->ctx)) o->rumble(o->ctx,hard_rumble?2:1,0.3f);
    }
    finish_after_virtual(h,out);
    return true;
}

bool marvel_stock_enemy_hurt(MarvelStockHurtHealth *h,const MarvelStockHurtPrepared *p,
                              uint32_t properties,const MarvelStockEnemyHurtOps *o,
                              MarvelStockHurtHealthOutcome *out)
{
    if (!h||!p||!o||!out||!p->numbers.target_is_enemy||h->player_health_slot||
        !o->known_ordinary_direct_source||!o->increase_player_combo||
        !o->reward_player_ko||!o->send_challenge_34)
        return false;
    if (!marvel_stock_hurt_health(h,p,properties,out)) return false;
    if (!out->accepted) return true;
    /* NonPlayerCharacter checks the local DamageInfoEx's base Damage,
     * not effective float, DamageDone, or the rounded amount. Its combo
     * method does nothing for a null Player damage owner. */
    if (o->can_increase_player_combo&&o->has_direct_player_owner&&p->numbers.damage>0.0f)
        o->increase_player_combo(o->ctx,!o->player_attack_stats||o->attack_energy_cost==0,o->hero_swap_attack);
    /* Enemy.Hurt pays and synchronously sends challenge #34 before its
     * outer Character.InternalHurt writes DamageDone or runs the KO reaction. */
    if (out->alive_before&&h->hp<=0) {
        o->reward_player_ko(o->ctx);
        o->send_challenge_34(o->ctx);
    }
    finish_after_virtual(h,out);
    return true;
}
