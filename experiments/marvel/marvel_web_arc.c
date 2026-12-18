#include "marvel_web_arc.h"
#include <math.h>
#include <limits.h>

static const float pi=3.1415927410125732f,tau=6.2831854820251465f;
static const float rad_per_deg=0.01745329238474369f;

static bool finite_vec(Vec3 p)
{return isfinite(p.x)&&isfinite(p.y)&&isfinite(p.z);}

static float length3(Vec3 p)
{
    const volatile float xx=p.x*p.x,yy=p.y*p.y,zz=p.z*p.z;
    const float d=(xx+yy)+zz;
    return (float)sqrt((double)d);
}

bool marvel_web_arc_start(MarvelWebArc *a,MarvelWebArcEntryState *entry,Character *c,
                          const MarvelWebArcStart *s)
{
    if(!a||!entry||!c||!s||!finite_vec(s->authored_anchor_offset)||
       !finite_vec(c->obj.pos)||!finite_vec(c->speed)||!isfinite(c->floorHeight)||
       !isfinite(s->start_height)||!isfinite(s->distance_start_speed)||!isfinite(s->distance_max_speed)||
       !isfinite(s->end_distance)||!isfinite(s->body_speed_factor)||s->body_speed_factor<=0.f||
       !isfinite(s->speed_ratio_min)||!isfinite(s->speed_ratio_max)||!isfinite(s->angle_start_degrees)||
       !isfinite(s->interrupt_cooldown)||!isfinite(s->controller_x)) return false;
    const float floor0=c->floorHeight>0.f?c->floorHeight:0.f;
    const Vec3 start={c->obj.pos.x,c->obj.pos.y,floor0+s->start_height};
    const Vec3 offset=s->authored_anchor_offset;
    const Vec3 anchor={start.x+(s->facing_right?offset.x:-offset.x),start.y+offset.y,start.z+offset.z};
    const Vec3 d={anchor.x-c->obj.pos.x,anchor.y-c->obj.pos.y,anchor.z-c->obj.pos.z};
    const float distance=length3(d),old_length=length3(c->speed);
    if(!finite_vec(anchor)||!finite_vec(d)||!isfinite(distance)||!isfinite(old_length)) return false;
    float blend=old_length/s->body_speed_factor;
    if(blend<0.f) blend=0.f;
    if(blend>1.f) blend=1.f;
    const volatile float ratio_add=blend*(s->speed_ratio_max-s->speed_ratio_min);
    float ratio=ratio_add+s->speed_ratio_min;
    if(anchor.y>c->obj.pos.y) ratio=1.f;
    float angle=0.f;
    if(d.x!=0.f||d.y!=0.f||d.z!=0.f){
        if(distance<=0.f) return false;
        const float v=-d.z/distance;
        const float clamped=v < -1.f ? -1.f : (v>1.f?1.f:v);
        angle=(float)acos((double)clamped)-1.5707963705062866f;
        if(fabsf(angle)<1.0000000116860974e-07f) angle=0.f;
    }
    const float direction=angle<0.f?-1.f:(angle>0.f?1.f:(s->facing_right?1.f:-1.f));
    const volatile double distance_add=((double)s->distance_max_speed-(double)s->distance_start_speed)*(double)ratio;
    *a=(MarvelWebArc){.attached_position=anchor,.angle=angle,.angle_direction=direction,
        .angle_speed=(direction*ratio)*(rad_per_deg*s->angle_start_degrees),.distance=distance,
        .distance_speed=(float)((double)s->distance_start_speed+distance_add),
        .target_distance=s->end_distance};
    *entry=(MarvelWebArcEntryState){.start_position=start,.previous_speed=c->speed,
        .local_timer=s->visible_on_screen?3.f:0.f,.cooldown=s->interrupt_cooldown,
        .holding=s->allow_lean&&s->controller_x!=0.f};
    c->collideWithCameraTop=false;
    c->accel=c->maxSpeed=(Vec3){0};
    return true;
}

bool marvel_web_arc_drive(const MarvelWebArc *a,Character *c,bool right,float dt,
                          void *world,MarvelWebFallThrough fall_through)
{
    if(!a||!c||!fall_through||!isfinite(dt)||dt<0.f||
       !isfinite(a->angle)||!isfinite(a->distance)||
       !isfinite(a->attached_position.x)||!isfinite(a->attached_position.y)||
       !isfinite(a->attached_position.z)||!isfinite(c->obj.pos.x)||
       !isfinite(c->obj.pos.y)||!isfinite(c->obj.pos.z)) return false;
    double tilt=(double)a->angle+1.5707963267948966;
    if(fabs(tilt)<1.0000000116860974e-07) tilt=0.;
    const float xy=(float)sin(tilt),vertical=-(float)cos(tilt);
    /* Vector2FromAngle(0 or float(pi)) is exactly (+/-1,0) after
     * the real component near-zero suppression. */
    const volatile float dx=(right?xy:-xy)*a->distance;
    const volatile float dy=0.f*xy*a->distance;
    const volatile float dz=vertical*a->distance;
    const Vec3 delta={(a->attached_position.x-dx)-c->obj.pos.x,
                      (a->attached_position.y-dy)-c->obj.pos.y,
                      (a->attached_position.z-dz)-c->obj.pos.z};
    c->maxSpeed=(Vec3){0};
    if(dt>0.f){
        const float inv=1.f/dt;
        c->speed=(Vec3){delta.x*inv,delta.y*inv,delta.z*inv};
        c->accel=(Vec3){fabsf(delta.x)*inv,fabsf(delta.y)*inv,fabsf(delta.z)*inv};
    } else c->speed=c->accel=(Vec3){0};
    return fall_through(world,c,true);
}

static int sign_non_nan(float x)
{return (x>0.f)-(x<0.f);}

MarvelWebArcStop marvel_web_arc_stop_gate(MarvelWebArcEntryState *entry,const MarvelWebArcContacts *m)
{
    if(!entry||!m) return MARVEL_WEB_ARC_STOP_UNSUPPORTED;
    if(!m->authority) return MARVEL_WEB_ARC_CONTINUE;
    if(!isfinite(m->camera_x)||!isfinite(m->playfield_x)||!isfinite(m->playfield_z)||
       !isfinite(entry->local_timer)) return MARVEL_WEB_ARC_STOP_UNSUPPORTED;
    const int facing=m->facing_right?1:-1;
    if((!m->camera_x||sign_non_nan(m->camera_x)==facing)&&
       (!m->playfield_x||sign_non_nan(m->playfield_x)==facing)&&
       m->playfield_z==0.f&&entry->local_timer>=0.f&&entry->reversals<=0)
        return MARVEL_WEB_ARC_CONTINUE;
    if((m->camera_x&&sign_non_nan(m->camera_x)!=facing)||
       (m->playfield_x&&sign_non_nan(m->playfield_x)!=facing)) entry->hit_wall=true;
    return MARVEL_WEB_ARC_STOP;
}

bool marvel_web_arc_turn(MarvelWebArc *a,MarvelWebArcEntryState *entry,const MarvelWebArcTurn *m,bool *lean)
{
    if(!a||!entry||!m||!lean||!isfinite(a->angle)||!isfinite(a->angle_direction)||
       !isfinite(a->angle_speed)||!isfinite(entry->local_timer)||!isfinite(a->attached_position.x)||
       !isfinite(a->attached_position.y)||!isfinite(m->position_x)||!isfinite(m->position_y)||
       !isfinite(m->controller_x)||!isfinite(m->reverse_height)||
       !isfinite(m->turn_around_x)||!isfinite(m->turn_around_degrees)) return false;
    if(m->position_y<a->attached_position.y+m->reverse_height&&!m->colliding_with_playfield){
        const int facing=m->facing_right?1:-1;
        const int speed=sign_non_nan(a->angle_speed)*facing;
        const int direction=sign_non_nan(a->angle_direction)*facing;
        const float gap=a->attached_position.x-m->position_x;
        const float turn=rad_per_deg*m->turn_around_degrees;
        const bool flip=((gap < -m->turn_around_x||
                          (double)a->angle>=3.141592653589793-(double)turn)&&speed>=0&&direction>=0)||
                        ((gap>m->turn_around_x||a->angle<=turn)&&speed<=0&&direction<=0);
        if(flip){
            if(entry->reversals==INT32_MAX) return false;
            a->angle_direction*=-1.f;
            ++entry->reversals;
            if(m->can_lean) entry->holding=m->controller_x!=0.f;
        }
        if(entry->reversals>=1) entry->local_timer=fminf(entry->local_timer,.05f);
    }
    *lean=false;
    if(m->can_lean){
        if(m->controller_x==0.f) entry->holding=false;
        else if(sign_non_nan(m->controller_x)==sign_non_nan(a->angle)) entry->holding=true;
        *lean=entry->holding;
    }
    return true;
}

bool marvel_web_arc_update(MarvelWebArc *a,const MarvelWebArcControl *m,float dt)
{
    if(!a||!m||!isfinite(dt)||dt<0.f||!isfinite(a->angle)||
       !isfinite(a->angle_speed)||!isfinite(a->angle_direction)||
       !isfinite(a->distance)||!isfinite(a->distance_speed)||!isfinite(a->target_distance)||
       !isfinite(m->selected_angle_accel_degrees)||!isfinite(m->selected_angle_max_degrees)||
       !isfinite(m->distance_accel)||!isfinite(m->distance_max_speed)||
       (m->leaning&&!isfinite(m->lean_speed_multiplier))||(m->collided_on_z&&!isfinite(m->collision_z)))
        return false;

    float angle_accel=rad_per_deg*m->selected_angle_accel_degrees;
    float angle_max=rad_per_deg*m->selected_angle_max_degrees;
    if(m->leaning){
        angle_accel*=m->lean_speed_multiplier;
        angle_max*=m->lean_speed_multiplier;
    }
    const volatile float speed_step=dt*m->distance_accel;
    if(a->distance_speed<m->distance_max_speed){
        a->distance_speed+=speed_step;
        if(a->distance_speed>m->distance_max_speed) a->distance_speed=m->distance_max_speed;
    } else if(a->distance_speed>m->distance_max_speed){
        a->distance_speed-=speed_step;
        if(a->distance_speed<m->distance_max_speed) a->distance_speed=m->distance_max_speed;
    }
    const volatile float distance_step=dt*a->distance_speed;
    if(a->distance<a->target_distance){
        a->distance+=distance_step;
        if(a->distance>a->target_distance) a->distance=a->target_distance;
    } else if(a->distance>a->target_distance){
        a->distance-=distance_step;
        if(a->distance<a->target_distance) a->distance=a->target_distance;
    }
    const volatile float a0=dt*angle_accel,a1=a0*a->angle_direction;
    a->angle_speed+=a1;
    a->angle_speed=a->angle_direction>=0.f?fminf(a->angle_speed,angle_max):fmaxf(a->angle_speed,-angle_max);
    const volatile float angle_step=dt*a->angle_speed;
    a->angle+=angle_step;
    if(!isfinite(a->angle)) return false;
    while(a->angle < -pi){
        const float old=a->angle;
        a->angle+=tau;
        if(a->angle==old) return false;
    }
    while(a->angle > pi){
        const float old=a->angle;
        a->angle-=tau;
        if(a->angle==old) return false;
    }
    if(m->collided_on_z){
        const float hit=(float)ceil((double)fabsf(m->collision_z));
        a->distance=fmaxf(a->distance-hit,4.f);
        a->target_distance=fmaxf(a->distance-(hit+16.f),4.f);
        a->distance_speed=m->distance_max_speed;
        a->angle_speed=angle_max*a->angle_direction;
    }
    return true;
}

bool marvel_web_arc_exit(Character *c,MarvelWebArcEntryState *e,const MarvelWebArcExit *s,
                         const MarvelWebArcExitOps *o)
{
    MarvelWebRoute route;
    if(!c||!e||!s||!o||!o->current_route||!o->next_route||!o->play_exit_sound||
       !o->current_route(o->ctx,c,&route)||!o->play_exit_sound(o->ctx,c,route==MARVEL_WEB_KICK))
        return false;
    if(c->currentAttack){
        if(!o->current_route(o->ctx,c,&route)) return false;
        if(route==MARVEL_WEB_KICK&&(!o->stop_existing_attack||!o->stop_existing_attack(o->ctx,c,false)))
            return false;
    }
    if(!o->next_route(o->ctx,c,&route)) return false;
    if(route==MARVEL_WEB_SWING||route==MARVEL_WEB_KICK) return true;
    if(!c->cls||!isfinite(s->hit_wall_speed_x)||!isfinite(s->hit_wall_auto_cooldown)||
       !isfinite(s->kick_repeat_cooldown)||!isfinite(s->kick_release_z)||!isfinite(s->normal_cooldown)||
       !isfinite(s->normal_release_z)||!isfinite(s->deceleration)) return false;
    const float max=charGravityMax(c),accel=charGravityAccel(c);
    if(!isfinite(max)||!isfinite(accel)) return false;
    c->collideWithCameraTop=true;
    c->maxSpeed=(Vec3){0.f,0.f,max};
    e->cooldown=0.f;
    if(e->hit_wall){
        c->speed=(Vec3){(s->faces_right?1.f:-1.f)*s->hit_wall_speed_x,0.f,0.f};
        e->auto_input_cooldown=s->hit_wall_auto_cooldown;
    }
    if(!o->current_route(o->ctx,c,&route)) return false;
    if(route==MARVEL_WEB_KICK){
        e->cooldown=s->kick_repeat_cooldown;
        c->speed.z=s->kick_release_z;
    } else {
        e->cooldown=s->normal_cooldown;
        c->speed.z=s->normal_release_z;
    }
    c->accel=(Vec3){s->deceleration,s->deceleration,accel};
    c->overrideDecel=c->accel;
    c->hasOverrideDecel=true;
    return true;
}

bool marvel_web_arc_visit(Character *c,MarvelWebArc *a,MarvelWebArcEntryState *e,MarvelWebEntryOwner *w,
                          const MarvelWebEntrySettings *settings,const MarvelWebEntryOps *entry,
                          const MarvelWebArcVisitOps *o,float dt)
{
    MarvelWebRoute route;
    if(!c||!a||!e||!w||!settings||!entry||!o||!isfinite(dt)||dt<0.f||!o->current_route||
       !o->play_loop_sound||!o->current_route(o->ctx,c,&route)||
       (route!=MARVEL_WEB_SWING&&route!=MARVEL_WEB_KICK)||
       !o->play_loop_sound(o->ctx,c,route==MARVEL_WEB_KICK)) return false;
    if(c->currentAttack){
        if(!o->current_route(o->ctx,c,&route)) return false;
        if(route==MARVEL_WEB_KICK&&
           (!o->update_existing_attack||!o->update_existing_attack(o->ctx,c,dt,false))) return false;
    }
    if(charIsFrozen(c)) return true;
    bool right;
    if(!o->facing_right||!o->facing_right(o->ctx,c,&right)||
       !marvel_web_arc_drive(a,c,right,dt,o->ctx,o->apply_fall_through)) return false;
    e->local_timer-=dt;
    e->cooldown-=dt;
    if(!o->current_route(o->ctx,c,&route)) return false;
    if(route!=MARVEL_WEB_SWING&&e->cooldown<0.f&&o->has_controller){
        bool pressed;
        if(!o->should_jump||!o->should_jump(o->ctx,c,&pressed)) return false;
        if(pressed) return marvel_web_request(c,w,settings,entry,MARVEL_WEB_SWING);
    }
    if(!o->current_route(o->ctx,c,&route)) return false;
    if(route!=MARVEL_WEB_KICK&&e->cooldown<0.f&&o->has_controller){
        bool pressed;
        if(!o->should_attack||!o->should_attack(o->ctx,c,&pressed)) return false;
        if(pressed) return marvel_web_request(c,w,settings,entry,MARVEL_WEB_KICK);
    }
    MarvelWebArcContacts contact;
    if(!o->read_contacts||!o->read_contacts(o->ctx,c,&contact)) return false;
    const MarvelWebArcStop stop=marvel_web_arc_stop_gate(e,&contact);
    if(stop==MARVEL_WEB_ARC_STOP_UNSUPPORTED) return false;
    if(stop==MARVEL_WEB_ARC_STOP)
        return o->stop_existing_swing&&o->stop_existing_swing(o->ctx,c);
    MarvelWebArcTurn turn;
    MarvelWebArcControl control;
    bool lean;
    if(!o->read_turn||!o->read_arc_control||!o->read_turn(o->ctx,c,&turn)||
       !o->current_route(o->ctx,c,&route)||
       !o->read_arc_control(o->ctx,c,route==MARVEL_WEB_KICK,&control)||
       !marvel_web_arc_turn(a,e,&turn,&lean)) return false;
    control.leaning=lean;
    return marvel_web_arc_update(a,&control,dt);
}
