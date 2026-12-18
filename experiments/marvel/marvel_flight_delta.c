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
