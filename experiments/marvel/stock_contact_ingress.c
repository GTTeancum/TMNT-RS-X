#include "stock_contact_ingress.h"
#include <limits.h>
#include <math.h>

static bool outcome(const MarvelStockIngressOps *o,MarvelStockIngressContact a,uintptr_t result,
                    MarvelStockIngressPath *path,MarvelStockIngressPath claimed)
{
    if (!result||!o->attacker_outcome||!o->attacker_outcome(o->ctx,a,result)) return false;
    *path=claimed;
    return true;
}
static bool unaffected(const MarvelStockIngressOps *o,MarvelStockIngressContact a,
                       MarvelStockIngressPath *path)
{
    uintptr_t result=0;
    return o->unaffected_result&&o->unaffected_result(o->ctx,&result)&&
           outcome(o,a,result,path,MARVEL_INGRESS_UNAFFECTED);
}
static bool ordinary_defense(const MarvelStockIngressOps *o,MarvelStockIngressContact a,uintptr_t r,
                             MarvelStockIngressPath *path,MarvelStockIngressPath d)
{
    return o->add_hit_to_processed&&o->add_hit_to_processed(o->ctx,a.damage)&&
           o->add_blocked_parried_or_dodged&&o->add_blocked_parried_or_dodged(o->ctx,a.damage,d)&&
           o->on_defense_reaction&&o->on_defense_reaction(o->ctx,a.damage,r,d)&&
           o->set_result_kind&&o->set_result_kind(o->ctx,r,d==MARVEL_INGRESS_BLOCK?4u:5u)&&
           o->set_pending_result&&o->set_pending_result(o->ctx,r)&&
           o->process_immediate_defense_result&&o->process_immediate_defense_result(o->ctx,r)&&
           outcome(o,a,r,path,d);
}
static bool dodged(const MarvelStockIngressOps *o,MarvelStockIngressContact a,MarvelStockIngressPath *path)
{
    uintptr_t r=0;
    if (!a.attacker||!a.damage||!o->create_default_result||!o->create_default_result(o->ctx,a,&r)||!r||
        !o->add_blocked_parried_or_dodged||!o->add_blocked_parried_or_dodged(o->ctx,a.damage,MARVEL_INGRESS_DODGE)||
        !o->on_defense_reaction||!o->on_defense_reaction(o->ctx,a.damage,r,MARVEL_INGRESS_DODGE)||
        !o->set_result_kind||!o->set_result_kind(o->ctx,r,9u))
        return false;
    /* No ordinary processed ledger, pending result, attacker outcome, #33
     * or shared immediate damage clock here. The real virtual dodge owns
     * any passive/energy side effects, at the original point. */
    *path=MARVEL_INGRESS_DODGE;
    return true;
}
static bool shape(const MarvelStockIngressOps *o,MarvelStockIngressContact a,bool parry,bool *valid)
{
    MarvelStockShieldContact box;
    if (!o->shield_contact_live||!o->shield_contact_live(o->ctx,a,&box)||box.owner_is_projectile)
        return false;
    if (parry) {
        *valid=false;
        if (!box.has_box_record||box.actual_box_type!=2u) return true;
        box.has_body_shield=false;
    }
    *valid=marvel_stock_valid_shield(box);
    return true;
}
bool marvel_stock_apply_confirmed_contact(const MarvelStockIngressOps *o,MarvelStockIngressContact a,
                                          bool dodge,MarvelStockIngressPath *path)
{
    if (!o||!path||!a.ordinary_local) return false;
    if (dodge) return dodged(o,a,path); /* source can carry a sentinel contact index here */
    bool skip;
    if (!o->clear_direct_apply_flag||!o->clear_direct_apply_flag(o->ctx)||
        !o->should_ignore||!o->should_ignore(o->ctx,a.damage,&skip)) return false;
    if (skip) return unaffected(o,a,path);

    uintptr_t r=0;
    MarvelStockIngressDamage d;
    if (!a.damage||!a.attacker||!o->read_vulnerability_rect_first||!o->read_vulnerability_rect_first(o->ctx,a.vulnerability_box)||
        !o->create_default_result||!o->create_default_result(o->ctx,a,&r)||!r||
        !o->set_last_attacker||!o->set_last_attacker(o->ctx,a.attacker)||
        !o->read_damage||!o->read_damage(o->ctx,a.damage,&d)||!d.extended)
        return false;
    bool valid,success;
    if (d.can_parry) {
        if (!shape(o,a,true,&valid)) return false;
        if (valid) {
            if (!o->is_successful_parry||!o->is_successful_parry(o->ctx,&success)) return false;
            if (success) return ordinary_defense(o,a,r,path,MARVEL_INGRESS_PARRY);
        }
    }
    if (d.can_block) {
        if (!shape(o,a,false,&valid)) return false;
        if (valid) {
            if (!o->is_successful_block||!o->is_successful_block(o->ctx,&success)) return false;
            if (success) return ordinary_defense(o,a,r,path,MARVEL_INGRESS_BLOCK);
        }
    }
    /* Source queries the actual same box and damage owner again here, not
     * a cached shape or whichever actor the collision initiated from. */
    if (!shape(o,a,false,&valid)) return false;
    if (valid) {
        if (d.used_for_grab&&d.can_block) {
            /* Fallback special grab result: just stamp 4 and return. No
             * processed ledger, defense handler, freeze, damage, or #33. */
            return o->set_result_kind&&o->set_result_kind(o->ctx,r,4u)&&
                   outcome(o,a,r,path,MARVEL_INGRESS_BLOCK);
        }
        unsigned shield;
        bool auto_block;
        if (!o->can_auto_block_and_type||!o->can_auto_block_and_type(o->ctx,a,&auto_block,&shield))
            return false;
        if (!auto_block&&(d.shield_breaker||(shield==0&&!d.can_block))) {
            if (!o->mark_passed_through_shield||!o->mark_passed_through_shield(o->ctx,r)) return false;
        } else if (auto_block||d.can_block||shield==1) {
            return ordinary_defense(o,a,r,path,MARVEL_INGRESS_BLOCK);
        } else return unaffected(o,a,path);
    }
    if (d.used_for_grab) return false; /* real grab admission and route outside this ordinary hurt seam */

    float e;
    bool invincible;
    if (!o->add_hit_to_processed||!o->add_hit_to_processed(o->ctx,a.damage)||
        !o->effective_damage||!o->effective_damage(o->ctx,a.damage,&e)||
        !isfinite(e)||(double)e<INT32_MIN||(double)e>INT32_MAX||
        !o->current_attack_invincible||!o->current_attack_invincible(o->ctx,&invincible))
        return false;
    if (invincible||!(((int32_t)e>0&&!(d.properties&2u))||(d.properties&1u)))
        return outcome(o,a,r,path,MARVEL_INGRESS_UNAFFECTED);
    if (!o->effective_damage(o->ctx,a.damage,&e)||!isfinite(e)||
        (e>0.0f&&(!o->register_hit||!o->register_hit(o->ctx))))
        return false;
    bool instant_ko;
    return o->is_instant_ko_box&&o->is_instant_ko_box(o->ctx,a.vulnerability_box,&instant_ko)&&
           o->internal_hurt_with_receipt&&o->internal_hurt_with_receipt(o->ctx,a.damage,r,instant_ko)&&
           outcome(o,a,r,path,MARVEL_INGRESS_HURT);
}
