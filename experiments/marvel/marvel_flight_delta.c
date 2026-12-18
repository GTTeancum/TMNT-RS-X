#include "marvel_flight_delta.h"
#include <math.h>

static float clamp(float x,float low,float high)
{
    if(high<low){const float t=low;low=high;high=t;}
    if(x<low) return low;
    if(x>high) return high;
    return x;
}

bool marvel_flight_setup_speeds(Character *c,bool can_fly,bool flying,const MarvelFlightSettings *s)
{
    if(!c) return false;
    if(!can_fly) return true;
    if(flying){
        c->accel.z=0.f;
        c->speed.z=0.f;
        c->maxSpeed.z=0.f;
        return true;
    }
    if(!s||!c->cls||!isfinite(s->jump_impulse)||!isfinite(c->speed.z)) return false;
    const float accel=charGravityAccel(c),max=charGravityMax(c);
    if(!isfinite(accel)||!isfinite(max)) return false;
    c->accel.z=accel;
    c->speed.z=clamp(c->speed.z,max,s->jump_impulse);
    c->maxSpeed.z=max;
    return true;
}

bool marvel_flight_update_speeds(Character *c,bool can_fly,bool flying,const MarvelFlightSettings *s,
                                 float offset,float input_drag,bool accelerating,float dt)
{
    if(!c) return false;
    if(!can_fly||!flying) return true;
    if(!s||!isfinite(offset)||offset<=0.f||!isfinite(input_drag)||!isfinite(dt)||dt<0.f||
       !isfinite(c->floorHeight)||!isfinite(c->obj.pos.z)||!isfinite(c->speed.z)||
       !isfinite(s->fly_z_max)||!isfinite(s->fly_z_accel)) return false;
    const float mode_drag=accelerating?s->fly_drag_accel:s->fly_drag_decel;
    const float drag=input_drag*mode_drag;
    /* The stock 3D body post-collision phase sets FloorHeightIgnoringPits
     * to Max(FloorHeight,0). The retained native floor is sampled here,
     * not a new terrain query and not the projected draw coordinate. */
    const float floor_without_pits=c->floorHeight>0.f?c->floorHeight:0.f;
    const float target=offset+floor_without_pits;
    const float dz=fabsf(c->obj.pos.z-target);
    const float max=s->fly_z_max*clamp(dz/offset,0.f,1.f);
    const bool rise=target>c->obj.pos.z;
    if(!isfinite(target)||!isfinite(drag)||!isfinite(max)) return false;
    if(fabsf(c->speed.z*dt)>dz)
        c->speed.z=(dz/dt)*(rise?1.f:-1.f);
    c->maxSpeed.z=rise?max:-max;
    c->accel=(Vec3){drag,drag,s->fly_z_accel};
    return true;
}


MarvelPlayerFlightResult marvel_flight_player_policy(Character *c,const MarvelFlightSettings *s,
                                                      const MarvelPlayerFlightOps *o,MarvelPlayerFlightSite site)
{
    if(!c||!o||!o->read_flight||!o->read_character_flying) return MARVEL_FLIGHT_UNSUPPORTED;
    bool fly,has_info,author_fly,want;
    switch(site){
    case MARVEL_FLIGHT_OWNER_TICK_EXIT:
        if(!o->read_character_flying(o->player,&has_info,&author_fly)) return MARVEL_FLIGHT_UNSUPPORTED;
        if(!has_info||!author_fly) return MARVEL_FLIGHT_CONTINUE;
        if(!o->read_flight(o->player,&fly)) return MARVEL_FLIGHT_UNSUPPORTED;
        if(!fly) return MARVEL_FLIGHT_CONTINUE;
        if(!o->consume_flight_buffer_if_active||
           !o->consume_flight_buffer_if_active(o->player,&want)) return MARVEL_FLIGHT_UNSUPPORTED;
        if(!want) return MARVEL_FLIGHT_CONTINUE;
        break;
    case MARVEL_FLIGHT_JUMP_APEX_OR_FALL:
        if(!isfinite(c->speed.z)) return MARVEL_FLIGHT_UNSUPPORTED;
        if(c->speed.z>=0.f) return MARVEL_FLIGHT_CONTINUE;
        if(!o->read_effective_jump_hold||
           !o->read_effective_jump_hold(o->player,&want)) return MARVEL_FLIGHT_UNSUPPORTED;
        if(!want) return MARVEL_FLIGHT_DESCENT_CONTINUES;
        if(!o->read_character_flying(o->player,&has_info,&author_fly)) return MARVEL_FLIGHT_UNSUPPORTED;
        if(!has_info||!author_fly) return MARVEL_FLIGHT_DESCENT_CONTINUES;
        if(!o->read_flight(o->player,&fly)) return MARVEL_FLIGHT_UNSUPPORTED;
        if(fly) return MARVEL_FLIGHT_DESCENT_CONTINUES;
        break;
    case MARVEL_FLIGHT_JUMP_QUICK:
    case MARVEL_FLIGHT_FALL_QUICK:
        if(!o->read_flight(o->player,&fly)) return MARVEL_FLIGHT_UNSUPPORTED;
        if(fly) return MARVEL_FLIGHT_CONTINUE;
        if(!o->should_jump||!o->should_jump(o->player,&want)) return MARVEL_FLIGHT_UNSUPPORTED;
        if(!want) return MARVEL_FLIGHT_CONTINUE;
        if(!o->read_character_flying(o->player,&has_info,&author_fly)) return MARVEL_FLIGHT_UNSUPPORTED;
        if(!has_info) return MARVEL_FLIGHT_CONTINUE;
        if(!o->can_quick_toggle||!o->can_quick_toggle(o->player,&want)) return MARVEL_FLIGHT_UNSUPPORTED;
        if(!want) return MARVEL_FLIGHT_CONTINUE;
        if(!o->read_character_flying(o->player,&has_info,&author_fly)||!has_info)
            return MARVEL_FLIGHT_UNSUPPORTED;
        if(!author_fly) return MARVEL_FLIGHT_CONTINUE;
        break;
    default: return MARVEL_FLIGHT_UNSUPPORTED;
    }
    if(!o->clear_flight_buffer||!o->write_flight||!o->clear_flight_buffer(o->player)||
       !o->write_flight(o->player,!fly)||!marvel_flight_setup_speeds(c,true,!fly,s))
        return MARVEL_FLIGHT_UNSUPPORTED;
    if(site==MARVEL_FLIGHT_FALL_QUICK&&(!o->enter_idle||!o->enter_idle(o->player)))
        return MARVEL_FLIGHT_UNSUPPORTED;
    return MARVEL_FLIGHT_TOGGLED;
}
