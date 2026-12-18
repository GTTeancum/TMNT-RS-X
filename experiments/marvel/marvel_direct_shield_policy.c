#include "marvel_direct_shield_policy.h"

enum { SHIELD_KIND_NORMAL=0, SHIELD_KIND_SHIELD=1 };

MarvelDirectShieldResult marvel_direct_shield_minus_one(MarvelDirectShieldRoute route,void *victim,
    void *typed_damage,void *typed_result,int vulnerability_index,const MarvelDirectShieldOps *o)
{
    if(route==MARVEL_DIRECT_SHIELD_NOT_SELECTED) return MARVEL_DIRECT_SHIELD_IGNORED;
    if(route!=MARVEL_DIRECT_SHIELD_VERIFIED_BASE||vulnerability_index!=-1)
        return MARVEL_DIRECT_SHIELD_UNSUPPORTED;
    if(!victim||!typed_damage||!typed_result||!o||!o->has_live_body_shield)
        return MARVEL_DIRECT_SHIELD_UNAVAILABLE;

    bool body_shield;
    if(!o->has_live_body_shield(o->ctx,victim,&body_shield)) return MARVEL_DIRECT_SHIELD_OWNER_ERROR;
    if(!body_shield) return MARVEL_DIRECT_SHIELD_CONTINUE_NO_SHIELD;
    if(!o->is_grab_detection||!o->can_be_blocked||!o->can_auto_block||
        !o->is_shield_breaker||!o->read_shield_type)
        return MARVEL_DIRECT_SHIELD_UNAVAILABLE;

    bool grab_detection,blockable;
    if(!o->is_grab_detection(o->ctx,typed_damage,&grab_detection))
        return MARVEL_DIRECT_SHIELD_OWNER_ERROR;
    if(grab_detection) {
        if(!o->can_be_blocked(o->ctx,typed_damage,&blockable)) return MARVEL_DIRECT_SHIELD_OWNER_ERROR;
        if(blockable) return MARVEL_DIRECT_SHIELD_STOP_UNAFFECTED;
    }

    bool auto_block,passes;
    if(!o->can_auto_block(o->ctx,victim,typed_damage,-1,-1,&auto_block)||
        !o->is_shield_breaker(o->ctx,typed_damage,&passes))
        return MARVEL_DIRECT_SHIELD_OWNER_ERROR;
    int32_t shield_type;
    if(!passes) {
        if(!o->read_shield_type(o->ctx,victim,&shield_type))
            return MARVEL_DIRECT_SHIELD_OWNER_ERROR;
        if(shield_type==SHIELD_KIND_NORMAL) {
            if(!o->can_be_blocked(o->ctx,typed_damage,&blockable))
                return MARVEL_DIRECT_SHIELD_OWNER_ERROR;
            passes=!blockable;
        }
    }
    if(!auto_block&&passes) {
        if(!o->mark_passed) return MARVEL_DIRECT_SHIELD_UNAVAILABLE;
        return o->mark_passed(o->ctx,typed_result)
            ? MARVEL_DIRECT_SHIELD_CONTINUE_PASSED : MARVEL_DIRECT_SHIELD_OWNER_ERROR;
    }

    if(!auto_block) {
        if(!o->can_be_blocked(o->ctx,typed_damage,&blockable)) return MARVEL_DIRECT_SHIELD_OWNER_ERROR;
        if(!blockable) {
            if(!o->read_shield_type(o->ctx,victim,&shield_type))
                return MARVEL_DIRECT_SHIELD_OWNER_ERROR;
            if(shield_type!=SHIELD_KIND_SHIELD) return MARVEL_DIRECT_SHIELD_STOP_UNAFFECTED;
        }
    }
    if(!o->register_processed_hit||!o->block_incoming) return MARVEL_DIRECT_SHIELD_UNAVAILABLE;
    if(!o->register_processed_hit(o->ctx,victim,typed_damage)||
        !o->block_incoming(o->ctx,victim,typed_damage,typed_result))
        return MARVEL_DIRECT_SHIELD_OWNER_ERROR;
    return MARVEL_DIRECT_SHIELD_STOP_BLOCKED;
}
