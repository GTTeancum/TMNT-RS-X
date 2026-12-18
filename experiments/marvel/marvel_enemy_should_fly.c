#include "marvel_enemy_should_fly.h"

bool marvel_enemy_should_fly(MarvelEnemyFlightDecisionRoute route,
    const void *enemy,const MarvelEnemyFlightDecisionOps *o,bool *out)
{
    if(route!=MARVEL_ENEMY_FLIGHT_DECISION_VERIFIED_BASE||!o||!enemy||!out||
       !o->is_flying)
        return false;
    bool flying,flag;
    if(!o->is_flying(o->ctx,enemy,&flying)) return false;
    if(flying) {
        uint32_t terrain;
        if(!o->active_playfield_flags_at_position2d||
           !o->active_playfield_flags_at_position2d(o->ctx,enemy,&terrain))
            return false;
        if(terrain&UINT32_C(0x200)) {
            *out=true;
            return true;
        }
    }

    if(!o->is_flying(o->ctx,enemy,&flying)) return false;
    if(!flying) {
        if(!o->limited_by_camblock||!o->limited_by_camblock(o->ctx,enemy,&flag))
            return false;
        if(flag) {
            const void *block;
            if(!o->find_actual_enemy_camblock||
               !o->find_actual_enemy_camblock(o->ctx,enemy,&block))
                return false;
            if(block) {
                if(!o->camblock_can_enter_flight||
                   !o->camblock_can_enter_flight(o->ctx,block,&flag))
                    return false;
                if(!flag) {
                    *out=false;
                    return true;
                }
            }
        }
    }

    if(!o->can_switch_to_target||!o->can_switch_to_target(o->ctx,enemy,&flag))
        return false;
    if(flag) {
        const void *target;
        if(!o->get_current_target||
           !o->get_current_target(o->ctx,enemy,&target))
            return false;
        if(target) {
            if(!o->selected_attack_requires_flight||
               !o->selected_attack_requires_flight(o->ctx,enemy,&flag))
                return false;
            if(flag) {
                *out=true;
                return true;
            }
            float timer;
            if(!o->switch_delay_timer||!o->switch_delay_timer(o->ctx,enemy,&timer))
                return false;
            if(timer<=0.f) {
                const void *current;
                if(!o->get_current_target(o->ctx,enemy,&current))
                    return false;
                if(current) {
                    float z,floor,offset;
                    if(!o->target_live_z||!o->target_live_z(o->ctx,target,&z)||
                       !o->retained_floor_height_ignoring_pits||
                       !o->retained_floor_height_ignoring_pits(o->ctx,enemy,&floor)||
                       !o->authored_global_flight_floor_offset||
                       !o->authored_global_flight_floor_offset(o->ctx,&offset))
                        return false;
                    *out=z>floor+offset/2.f;
                    return true;
                }
            }
        }
    }

    float timer;
    if(!o->recover_delay_timer||!o->recover_delay_timer(o->ctx,enemy,&timer))
        return false;
    if(timer<=0.f) {
        if(!o->is_authored_flying_type||!o->is_authored_flying_type(o->ctx,enemy,&flag))
            return false;
        if(flag) {
            if(!o->can_switch_to_target(o->ctx,enemy,&flag))
                return false;
            if(!flag) {
                *out=true;
                return true;
            }
        }
    }
    if(!o->is_flying(o->ctx,enemy,&flying)) return false;
    *out=flying;
    return true;
}
