#include "marvel_web_arc.h"
#include <math.h>

static const float pi=3.1415927410125732f,tau=6.2831854820251465f;
static const float rad_per_deg=0.01745329238474369f;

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
