#include "marvel_cosmic_hold_policy.h"

#include <math.h>
#include <stddef.h>

static MarvelCosmicHoldResult check_route(MarvelCosmicHoldRoute route,void *victim,
    const MarvelCosmicHoldOps *ops)
{
    if(route==MARVEL_HOLD_NOT_SELECTED) return MARVEL_HOLD_IGNORED;
    if(route!=MARVEL_HOLD_VERIFIED_LOCAL) return MARVEL_HOLD_UNSUPPORTED;
    return victim&&ops ? MARVEL_HOLD_UPDATED : MARVEL_HOLD_UNAVAILABLE;
}

MarvelCosmicHoldResult marvel_cosmic_hold_on_hit(MarvelCosmicHoldRoute route,void *victim,
    const MarvelCosmicHoldAdmission *hit,const MarvelCosmicHoldOps *o)
{
    MarvelCosmicHoldResult r=check_route(route,victim,o);
    if(r!=MARVEL_HOLD_UPDATED) return r;
    if(!hit) return MARVEL_HOLD_UNAVAILABLE;
    if(!hit->actual_extended_result||!hit->did_damage||!hit->typed_damage||
        !hit->attack_stats||!hit->resolved_attack_stats_damage_type||
        !hit->damage_can_inflict) return MARVEL_HOLD_IGNORED;

    bool can_apply=false;
    if(!o->can_apply) return MARVEL_HOLD_UNAVAILABLE;
    if(!o->can_apply(o->ctx,victim,&can_apply)) return MARVEL_HOLD_OWNER_ERROR;
    if(!can_apply||hit->attack_id==MARVEL_COSMIC_HOLD_PULSE_ID) return MARVEL_HOLD_IGNORED;

    const char *path=hit->resolved_cosmic_fx_path;
    if(!o->has_exact_residual_route||!o->add_indefinite||!o->clone_damage_and_set_residual||
        !o->clone_residual_type_and_install||!o->set_type_does_knockdown||
        !o->set_type_freeze_duration||!o->set_damage_is_knockdown||
        !o->set_referenced_attack_shake_duration||(path&&path[0]&&!o->remember_fx_path))
        return MARVEL_HOLD_UNAVAILABLE;
    if(!o->has_exact_residual_route(o->ctx,victim)) return MARVEL_HOLD_UNSUPPORTED;
    if(path&&path[0]&&!o->remember_fx_path(o->ctx,victim,path)) return MARVEL_HOLD_OWNER_ERROR;
    if(!o->add_indefinite(o->ctx,victim)) return MARVEL_HOLD_OWNER_ERROR;

    void *residual=NULL,*cloned_type=NULL;
    if(!o->clone_damage_and_set_residual(o->ctx,victim,hit->typed_damage,&residual)||!residual||
        !o->clone_residual_type_and_install(o->ctx,residual,&cloned_type)||!cloned_type||
        !o->set_type_does_knockdown(o->ctx,cloned_type,false)||
        !o->set_type_freeze_duration(o->ctx,cloned_type,0.0f)||
        !o->set_damage_is_knockdown(o->ctx,residual,false)||
        !o->set_referenced_attack_shake_duration(o->ctx,residual,0.0f))
        return MARVEL_HOLD_OWNER_ERROR;
    return MARVEL_HOLD_ADMISSION_DISPATCHED;
}

MarvelCosmicHoldResult marvel_cosmic_hold_on_started(MarvelCosmicHoldRoute route,void *victim,
    MarvelCosmicHoldClock *clock,const MarvelCosmicHoldOps *o)
{
    MarvelCosmicHoldResult r=check_route(route,victim,o);
    if(r!=MARVEL_HOLD_UPDATED) return r;
    if(!clock||!o->start_attached_fx) return MARVEL_HOLD_UNAVAILABLE;
    if(!o->start_attached_fx(o->ctx,victim)) return MARVEL_HOLD_OWNER_ERROR;
    clock->interval_elapsed=0.0f;
    clock->additional_hits=0;
    return MARVEL_HOLD_UPDATED;
}

MarvelCosmicHoldResult marvel_cosmic_hold_on_update(MarvelCosmicHoldRoute route,void *victim,
    MarvelCosmicHoldClock *clock,float dt,const MarvelCosmicHoldOps *o)
{
    MarvelCosmicHoldResult r=check_route(route,victim,o);
    if(r!=MARVEL_HOLD_UPDATED) return r;
    if(!clock||!o->update_attached_fx||!o->read_is_dead||!o->read_interval||
        !o->read_max_additional_hits||!o->read_is_knocked_down||!o->read_authority||
        !o->has_exact_residual_route||!o->get_owned_residual||!o->refresh_residual_attack||
        !o->set_residual_attack_id||!o->read_residual_damage||!o->set_residual_damage||
        !o->apply_direct_from_victim||!o->remove_if_present)
        return MARVEL_HOLD_UNAVAILABLE;
    if(!o->has_exact_residual_route(o->ctx,victim)) return MARVEL_HOLD_UNSUPPORTED;

    bool value=false;
    if(!o->update_attached_fx(o->ctx,victim)||!o->read_is_dead(o->ctx,victim,&value))
        return MARVEL_HOLD_OWNER_ERROR;
    if(value) return MARVEL_HOLD_UPDATED;
    clock->interval_elapsed+=dt;
    float min_interval=0.0f;
    if(!o->read_interval(o->ctx,&min_interval)) return MARVEL_HOLD_OWNER_ERROR;
    if(!(clock->interval_elapsed>=min_interval)) return MARVEL_HOLD_UPDATED;
    int32_t max_hits;
    if(!o->read_max_additional_hits(o->ctx,&max_hits)) return MARVEL_HOLD_OWNER_ERROR;
    if(clock->additional_hits>=max_hits) return MARVEL_HOLD_UPDATED;
    if(!o->read_is_knocked_down(o->ctx,victim,&value)) return MARVEL_HOLD_OWNER_ERROR;
    if(value) return MARVEL_HOLD_UPDATED;
    if(!o->read_is_dead(o->ctx,victim,&value)) return MARVEL_HOLD_OWNER_ERROR;
    if(value) return MARVEL_HOLD_UPDATED;
    clock->interval_elapsed=0.0f;
    ++clock->additional_hits; /* prior count < int32 max_hits; cannot overflow */
    if(!o->read_authority(o->ctx,victim,&value)) return MARVEL_HOLD_OWNER_ERROR;
    if(value) {
        void *residual=NULL;
        float previous;
        if(!o->get_owned_residual(o->ctx,victim,&residual)||!residual||
            !o->refresh_residual_attack(o->ctx,residual,false)||
            !o->set_residual_attack_id(o->ctx,residual,MARVEL_COSMIC_HOLD_PULSE_ID)||
            !o->read_residual_damage(o->ctx,residual,&previous))
            return MARVEL_HOLD_OWNER_ERROR;
        const float half=previous*0.5f; /* stock multiplies in single precision */
        if(!o->set_residual_damage(o->ctx,residual,(float)ceil((double)half))||
            !o->apply_direct_from_victim(o->ctx,victim,residual,-1))
            return MARVEL_HOLD_OWNER_ERROR;
        /* Do not use residual after direct dispatch: the hit can remove it. */
    }
    const int32_t hits_after_dispatch=clock->additional_hits;
    if(!o->read_max_additional_hits(o->ctx,&max_hits)) return MARVEL_HOLD_OWNER_ERROR;
    if(hits_after_dispatch>=max_hits&&!o->remove_if_present(o->ctx,victim))
        return MARVEL_HOLD_OWNER_ERROR;
    return MARVEL_HOLD_PULSE_PROCESSED;
}

MarvelCosmicHoldResult marvel_cosmic_hold_on_ended(MarvelCosmicHoldRoute route,void *victim,
    const MarvelCosmicHoldOps *o)
{
    MarvelCosmicHoldResult r=check_route(route,victim,o);
    if(r!=MARVEL_HOLD_UPDATED) return r;
    if(!o->end_attached_fx||!o->clear_animation_offset||
        !o->reset_animation_color_white||!o->clear_residual)
        return MARVEL_HOLD_UNAVAILABLE;
    if(!o->end_attached_fx(o->ctx,victim)||!o->clear_animation_offset(o->ctx,victim)||
        !o->reset_animation_color_white(o->ctx,victim)||!o->clear_residual(o->ctx,victim))
        return MARVEL_HOLD_OWNER_ERROR;
    return MARVEL_HOLD_UPDATED;
}
