#include "stock_displacement.h"
#include <math.h>
#include <limits.h>

static const MarvelRingPoint one={1.0f,1.0f,1.0f};

static bool finite_v(MarvelRingPoint p)
{
    return isfinite(p.x)&&isfinite(p.y)&&isfinite(p.z);
}
static bool nonzero_v(MarvelRingPoint p)
{
    return p.x!=0.0f||p.y!=0.0f||p.z!=0.0f;
}

/* Preserve the individual float operations; the executable does not use
 * fused multiply/add here. */
static float times(float x,float y)
{
    const volatile float value=x*y;
    return value;
}

static float update_speed(float t,float speed,float accel,float decel,float target)
{
    const bool need_decel=fabsf(speed)>fabsf(target);
    const float magnitude=fabsf(need_decel?decel:accel);
    const float step=speed<target?magnitude:-magnitude;
    if (step==0.0f) return speed;
    const float moved=speed+times(step,t);
    if (step>0.0f&&moved>target) return target;
    if (step<0.0f&&moved<target) return target;
    return moved;
}
static MarvelRingPoint make_scaled(MarvelRingPoint p,float factor,MarvelRingPoint axes)
{
    return (MarvelRingPoint){times(times(p.x,factor),axes.x),
                             times(times(p.y,factor),axes.y),
                             times(times(p.z,factor),axes.z)};
}

void marvel_stock_reset_speed(MarvelSoloBody *b,MarvelStockDisplacement *s)
{
    b->acceleration=b->speed=b->max_speed=(MarvelRingPoint){0};
    b->has_decel_override=false;
    s->factor=1.0f;
    s->acceleration_factor=s->max_speed_factor=one;
}

void marvel_stock_reset_gravity(MarvelStockDisplacement *s)
{
    if (s->gravity_modified) {
        s->acceleration_factor=s->previous_gravity_accel_factor;
        s->max_speed_factor=s->previous_gravity_max_factor;
        s->gravity_modified=false;
    }
}

void marvel_stock_apply_gravity(MarvelStockDisplacement *s,bool owner_allows,
                                 MarvelRingPoint acceleration_factor,MarvelRingPoint max_speed_factor)
{
    if (!owner_allows) return;
    marvel_stock_reset_gravity(s);
    s->previous_gravity_accel_factor=s->acceleration_factor;
    s->previous_gravity_max_factor=s->max_speed_factor;
    s->acceleration_factor=acceleration_factor;
    s->max_speed_factor=max_speed_factor;
    s->gravity_modified=true;
}

void marvel_stock_rigid_body_note_position(MarvelStockDisplacement *s,MarvelRingPoint old,
                                           MarvelRingPoint next)
{
    if (s&&!s->invalid_quadrant)
        s->invalid_quadrant=fabsf(old.x-next.x)>0x1p-149f || fabsf(old.y-next.y)>0x1p-149f;
}
bool marvel_stock_rigid_body_set_position(MarvelSoloBody *b,MarvelStockDisplacement *s,MarvelRingPoint p)
{
    if (!b||!s||!finite_v(p)) return false;
    marvel_stock_rigid_body_note_position(s,b->p,p);
    b->p=p;
    return true;
}
static bool quadrant_axis(float p,int32_t *out)
{
    if (!isfinite(p)||(double)p<INT32_MIN||(double)p>INT32_MAX) return false;
    int32_t n=(int32_t)p;
    *out=n>=0?n/256:(int32_t)(-((-(int64_t)n+255)/256));
    return true;
}
bool marvel_stock_rigid_body_get_quadrant(const MarvelSoloBody *b,MarvelStockDisplacement *s,int xy[2])
{
    if (!b||!s||!xy) return false;
    if (s->invalid_quadrant) {
        int32_t x,y;
        if (!quadrant_axis(b->p.x+(float)b->box.x+(float)(b->box.w/2),&x)||
            !quadrant_axis(b->p.y+(float)b->box.y+(float)(b->box.h/2),&y))
            return false;
        s->quadrant_x=x;
        s->quadrant_y=y;
        s->invalid_quadrant=false;
    }
    xy[0]=(int)s->quadrant_x;xy[1]=(int)s->quadrant_y;
    return true;
}

bool marvel_stock_rigid_body_tick(MarvelSoloBody *b,MarvelStockDisplacement *s,float dt)
{
    if (!b||!s||!isfinite(dt)||dt<0.0f) return false;
    if (!b->enabled) return true;
    if (!finite_v(b->p)||!finite_v(b->speed)||!finite_v(b->max_speed)||!finite_v(b->acceleration)||
        (b->has_decel_override&&!finite_v(b->override_deceleration))||!isfinite(s->factor)||
        !finite_v(s->acceleration_factor)||!finite_v(s->max_speed_factor)||
        !finite_v(s->playfield_passive_speed)) return false;
    if (b->displaced_by_tick) b->previous=b->intermediate=b->p;
    b->terrain_flags=0;
    b->terrain_collision=(MarvelRingPoint){0};
    s->pushed_against=0;
    s->was_inside_pit=s->inside_pit;
    s->inside_pit=false;
    if (b->displacement_enabled) {
        const MarvelRingPoint a=make_scaled(b->acceleration,s->factor,s->acceleration_factor);
        const MarvelRingPoint d=make_scaled(b->has_decel_override?b->override_deceleration:b->acceleration,
                                           s->factor,s->acceleration_factor);
        b->speed=(MarvelRingPoint){
            update_speed(dt,b->speed.x,a.x,d.x,b->max_speed.x),
            update_speed(dt,b->speed.y,a.y,d.y,b->max_speed.y),
            update_speed(dt,b->speed.z,a.z,d.z,b->max_speed.z)
        };
        if (nonzero_v(b->speed)) {
            const MarvelRingPoint v={times(b->speed.x,dt),times(b->speed.y,dt),times(b->speed.z,dt)};
            const MarvelRingPoint step=make_scaled(v,s->factor,s->max_speed_factor);
            b->p.x+=step.x; b->p.y+=step.y; b->p.z+=step.z;
            s->invalid_quadrant=true;
        }
    }
    /* Passive speed is applied after the disabled-displacement branch too,
     * so actor-local Freezable alone does not gate an authored conveyor. */
    if (s->playfield_passive_enabled&&nonzero_v(s->playfield_passive_speed)) {
        b->p.x+=times(s->playfield_passive_speed.x,dt);
        b->p.y+=times(s->playfield_passive_speed.y,dt);
        b->p.z+=times(s->playfield_passive_speed.z,dt);
        s->invalid_quadrant=true;
        s->playfield_passive_speed=(MarvelRingPoint){0};
    }
    marvel_stock_reset_gravity(s);
    return true;
}
