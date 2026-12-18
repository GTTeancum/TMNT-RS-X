#include "stock_attack_outcome.h"
#include <math.h>

bool marvel_stock_attack_outcome(MarvelStockOutcomeActor who,MarvelSoloBody *body,
                                  MarvelStockOutcomeResult r,const MarvelStockOutcomeOps *o)
{
    if (!body||!o||!r.ordinary_local_opponent||r.kind==8u||!o->read_current_attack||
        !o->mark_current_damage_has_hit||(r.extended&&r.kind!=1u&&!o->spawn_hit_fx))
        return false;
    if (who==MARVEL_OUTCOME_PLAYER) {
        if (!o->refresh_in_combat_timer||!o->enemy_in_team_swap_range||!o->set_team_swap_target||
            !o->player_is_on_ground||!o->is_in_air_attack||!o->has_air_attack_ground_impact||!o->append_ground_impact_target||
            !o->current_damage_has_hit||!o->is_in_aerial_attack||!o->start_stagger)
            return false;
    } else if (who==MARVEL_OUTCOME_ENEMY) {
        if (!o->enemy_in_stagger_state_12||!o->start_stagger||!o->enemy_apply_parry_stagger_pushback)
            return false;
    } else return false;
    /* Engine AttackResult.DidDamage is classification 0, not DamageDone>0.
     * Base class skips result 1, otherwise runs extended FX BEFORE gating
     * the current attack's hit latch and displacement by result kind. */
    const bool did_damage=r.kind==0u;
    if (r.kind!=1u) {
        if (r.extended) o->spawn_hit_fx(o->ctx,&r);
        if (r.victim_present&&(did_damage||r.kind==4u||r.kind==5u)) {
            const MarvelStockOutcomeLive l=o->read_current_attack(o->ctx);
            if (l.has_current_damage) o->mark_current_damage_has_hit(o->ctx);
            if (l.has_current_attack) {
                if (!isfinite(l.vertical_impulse)||!isfinite(l.horizontal_speed_factor)) return false;
                if (l.stop_displacement_on_impact) body->speed.x=body->max_speed.x=0.0f;
                if (l.vertical_impulse>0.0f) body->speed.z=l.vertical_impulse;
                if (l.horizontal_speed_factor!=1.0f) {
                    body->speed.x*=l.horizontal_speed_factor;
                    body->speed.y*=l.horizontal_speed_factor;
                    body->max_speed.x*=l.horizontal_speed_factor;
                    body->max_speed.y*=l.horizontal_speed_factor;
                }
            }
        }
    }
    if (who==MARVEL_OUTCOME_ENEMY) {
        if (r.victim_present&&(r.kind==5u||r.kind==6u)&&
            !o->enemy_in_stagger_state_12(o->ctx)&&
            o->start_stagger(o->ctx,r.victim_is_character?r.victim:0))
            o->enemy_apply_parry_stagger_pushback(o->ctx);
        return true;
    }
    if (r.kind!=1u) o->refresh_in_combat_timer(o->ctx);
    if (did_damage&&r.victim_present&&r.victim_is_enemy&&
        o->enemy_in_team_swap_range(o->ctx,r.victim))
        o->set_team_swap_target(o->ctx,r.victim);
    if (r.kind==4u&&!o->player_is_on_ground(o->ctx)) {
        /* Ordinary attack scope excludes the GrabAntic ResetSpeed/Idle arm. */
        body->speed.x=body->max_speed.x=0.0f;
    }
    if (r.kind==5u&&o->start_stagger(o->ctx,0)) return true;
    if (o->is_in_air_attack(o->ctx)&&o->has_air_attack_ground_impact(o->ctx)&&did_damage)
        o->append_ground_impact_target(o->ctx,r.victim);
    if (o->current_damage_has_hit(o->ctx)&&o->is_in_aerial_attack(o->ctx))
        body->speed.z=0.0f;
    return true;
}


static int32_t subtract_i4(int32_t a,int32_t b)
{
    const uint32_t bits=(uint32_t)a-(uint32_t)b;
    return bits<=INT32_MAX?(int32_t)bits:
           INT32_MIN+(int32_t)(bits-UINT32_C(0x80000000));
}

bool marvel_stock_victim_dispatch(const MarvelStockVictimDispatch *o,void *live_result,
                                  int32_t old_hp,int32_t old_reinforced_hp)
{
    if (!o||!live_result||!o->local_authority_or_disconnected||!o->current_hp||!o->reinforced_hp||
        !o->is_dead||!o->horizontal_flip||!o->position||!o->set_pending_result||
        !o->process_attack_result||!o->send_to_all_33)
        return false;
    MarvelStockAttackExtra a={0};
    o->set_pending_result(o->ctx,live_result);
    a.hp_lost=subtract_i4(old_hp,o->current_hp(o->ctx));
    a.reinforced_hp_lost=subtract_i4(old_reinforced_hp,o->reinforced_hp(o->ctx));
    o->process_attack_result(o->ctx,live_result,false);
    a.hp=o->current_hp(o->ctx);
    a.is_dead=o->is_dead(o->ctx);
    a.position=o->position(o->ctx);
    a.flipped=o->horizontal_flip(o->ctx);
    o->send_to_all_33(o->ctx,live_result,a,false,false);
    return true;
}
