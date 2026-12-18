#include "marvel_web_entry.h"
#include <math.h>

static bool finite_vec(Vec3 p)
{return isfinite(p.x)&&isfinite(p.y)&&isfinite(p.z);}

static float height(const MarvelWebEntrySettings *s,MarvelWebRoute next)
{return next==MARVEL_WEB_KICK?(float)s->kick_start_height:s->swing_start_height;}

static float mix(float x,float y,float t)
{
    /* ParisMath.Lerp promotes both endpoints and the finished phase to
     * double, then rounds the result to float. Prevent fused contraction. */
    const volatile double product=((double)y-(double)x)*(double)t;
    return (float)((double)x+product);
}

bool marvel_web_request(Character *c,MarvelWebEntryOwner *w,const MarvelWebEntrySettings *s,
                        const MarvelWebEntryOps *o,MarvelWebRoute wanted)
{
    if(!c||!w||!s||!o||!o->change_existing_route||
       (wanted!=MARVEL_WEB_SWING&&wanted!=MARVEL_WEB_KICK)) return false;
    const float h=height(s,wanted);
    if(!isfinite(h)||!isfinite(c->obj.pos.z)) return false;
    if(fabsf(c->obj.pos.z-h)>2.f){
        w->next=wanted;
        return o->change_existing_route(o->ctx,c,MARVEL_WEB_PREPARE);
    }
    return o->change_existing_route(o->ctx,c,wanted);
}

bool marvel_web_prepare_enter(Character *c,MarvelWebEntryOwner *w,const MarvelWebEntryOps *o)
{
    const char *clip=NULL;
    if(!c||!w||!o||!o->real_jump_up_clip) return false;
    if(w->next==MARVEL_WEB_NO_ROUTE) w->next=MARVEL_WEB_SWING;
    if((w->next!=MARVEL_WEB_SWING&&w->next!=MARVEL_WEB_KICK)||
       !o->real_jump_up_clip(o->ctx,c,&clip)||!clip||!*clip) return false;
    charPlayAnimation(c,clip,false,1.f);
    c->collideWithCameraTop=false;
    w->start_position=c->obj.pos;
    w->local_timer=0.f;
    return finite_vec(w->start_position);
}

bool marvel_web_prepare_tick(Character *c,MarvelWebEntryOwner *w,const MarvelWebEntrySettings *s,
                             const MarvelWebEntryOps *o,float dt)
{
    if(!c||!w||!s||!o||!o->set_fall_through||!o->change_existing_route) return false;
    if(charIsFrozen(c)) return true;
    if(!isfinite(dt)||dt<0.f||!isfinite(w->local_timer)||!isfinite(s->adjust_time)||
       s->adjust_time<=0.f||!isfinite(c->floorHeight)||
       !finite_vec(c->obj.pos)||!finite_vec(w->start_position)) return false;
    if(w->next!=MARVEL_WEB_SWING&&w->next!=MARVEL_WEB_KICK) return false;
    const float floor0=c->floorHeight>0.f?c->floorHeight:0.f;
    const float z=height(s,w->next)+floor0;
    if(!isfinite(z)) return false;
    w->local_timer+=dt;
    float t=w->local_timer/s->adjust_time;
    if(t<0.f)t=0.f;
    if(t>1.f)t=1.f;
    const volatile float square=t*t;
    const float shaped=square*t;
    const Vec3 start=w->start_position;
    const float desired_z=fmaxf(start.z,mix(start.z,z,shaped));
    const Vec3 delta={mix(start.x,start.x,shaped)-c->obj.pos.x,
                      mix(start.y,start.y,shaped)-c->obj.pos.y,
                      desired_z-c->obj.pos.z};
    c->maxSpeed=(Vec3){0};
    if(dt>0.f){
        const float inv=1.f/dt; /* FNA Vector3 / float uses one reciprocal. */
        c->speed=(Vec3){delta.x*inv,delta.y*inv,delta.z*inv};
        c->accel=(Vec3){fabsf(delta.x)*inv,fabsf(delta.y)*inv,fabsf(delta.z)*inv};
    } else c->speed=c->accel=(Vec3){0};
    if(!o->set_fall_through(o->ctx,c,true)) return false;
    return shaped<1.f||o->change_existing_route(o->ctx,c,w->next);
}

bool marvel_web_prepare_exit(Character *c,MarvelWebEntryOwner *w,const MarvelWebEntrySettings *s)
{
    if(!c||!c->cls||!w||!s||!isfinite(s->release_speed_z)||!isfinite(s->deceleration)) return false;
    const float max=charGravityMax(c),accel=charGravityAccel(c);
    if(!isfinite(max)||!isfinite(accel)) return false;
    w->next=MARVEL_WEB_NO_ROUTE;
    c->collideWithCameraTop=true;
    c->maxSpeed=(Vec3){0.f,0.f,max};
    c->speed.z=s->release_speed_z;
    c->accel=(Vec3){s->deceleration,s->deceleration,accel};
    return true;
}
