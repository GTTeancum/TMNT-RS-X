#ifndef OPENING_LIGHT_PARTICLE_RUNTIME_H
#define OPENING_LIGHT_PARTICLE_RUNTIME_H
#include "opening_light_emitter_rng.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

enum { MLP_POOL_INITIAL=128, MLP_OWNER_MAX=16 };
/* Owner cap: one central + five entries at three successful attempts max. */
typedef struct {
    MfxVec3 initial, offset, world, speed;
    float direction, tilt, age, lifetime;
    float accel_delay, scale_delay, rotation_delay, scale, rotation;
    float frame_delay, frame_time;
    float x, y;
    unsigned pattern, frame, idle_loops;
    int bounce_limit;
    bool active, pending_end, animator_paused, animator_finished;
    bool birth_flip, art_flip, just_changed;
} MlpParticle;
typedef struct { MlpParticle *slots; size_t size; } MlpPool;
typedef struct {
    MlpPool *pool;
    MlfEmitter emitter;
    size_t ordered[MLP_OWNER_MAX];
    unsigned count;
    float instance_age;
    MfxVec3 passive_speed;
    bool started, finished, poisoned;
} MlpOwner;
typedef struct {
    MlpOwner *owner;
    MlfSharedRaw next_word;
    void *rng;
} MlpDueCtx;
typedef struct {
    const char *animation_path,*idle_clip;
    unsigned frame;
    float x,y,world_y,scale,radians;
    bool flipped;
} MlpDrawIdentity;

static inline bool mlp_finite_vec(MfxVec3 v)
{ return isfinite(v.x)&&isfinite(v.y)&&isfinite(v.z); }
static inline MfxVec3 mlp_add(MfxVec3 a,MfxVec3 b)
{ return (MfxVec3){a.x+b.x,a.y+b.y,a.z+b.z}; }
static inline float mlp_authored_delay(unsigned p,unsigned i)
{ return (p<2 && i==0) ? .06f : .04f; }

static inline bool mlp_pool_grow(MlpPool *p)
{
    size_t prior=p->size,next;
    if (!prior) next=MLP_POOL_INITIAL;
    else {
        if (prior>SIZE_MAX-prior/2u) return false;
        next=prior+prior/2u;
    }
    if (next<=prior || next>SIZE_MAX/sizeof(*p->slots)) return false;
    MlpParticle *new_slots=realloc(p->slots,next*sizeof(*p->slots));
    if (!new_slots) return false;
    memset(new_slots+prior,0,(next-prior)*sizeof(*new_slots));
    p->slots=new_slots; p->size=next;
    return true;
}
static inline bool mlp_pool_init(MlpPool *p)
{
    if (!p) return false;
    *p=(MlpPool){0};
    return mlp_pool_grow(p);
}
static inline void mlp_pool_destroy(MlpPool *p)
{
    if (!p) return;
    free(p->slots); *p=(MlpPool){0};
}
/* System.ReleaseSystem releases surviving owner entries in forward order.
 * The scoped Light project has no child emitters or message handlers to release. */
static inline void mlp_owner_release(MlpOwner *o)
{
    if (!o || !o->pool) return;
    for (unsigned i=0;i<o->count;++i)
        o->pool->slots[o->ordered[i]]=(MlpParticle){0};
    MlpPool *pool=o->pool;
    *o=(MlpOwner){.pool=pool};
}
static inline float mlp_update_speed(float current,float accel,float target,float dt)
{
    if (accel==0.0f) return current;
    float signed_accel=current<target ? fabsf(accel) : -fabsf(accel);
    float next=current+signed_accel*dt;
    if ((signed_accel>0.0f && next>target) ||
        (signed_accel<0.0f && next<target)) return target;
    return next;
}
static inline bool mlp_accept_prepared(void *context,const MlfPreparedParticle *b)
{
    MlpDueCtx *d=context;
    if (!d || !d->owner || !d->owner->pool || !b ||
        b->pattern_index>=MLF_LIGHT_ENTRY_COUNT || b->speed_ratio!=1.0f ||
        !isfinite(b->lifetime)||b->lifetime<=0.0f||
        !isfinite(b->initial_rotation_delay)||!isfinite(b->direction_radians)||
        !isfinite(b->tilt_radians)||!mlp_finite_vec(b->initial_world)||
        !mlp_finite_vec(b->initial_local_offset)) return false;
    MlpOwner *o=d->owner;
    if (o->count>=MLP_OWNER_MAX) return false;
    MlpPool *pool=o->pool;
    size_t i=0;
    while (i<pool->size && pool->slots[i].active) ++i;
    if (i==pool->size && !mlp_pool_grow(pool)) return false;
    MlpParticle *p=pool->slots+i;
    unsigned row=b->pattern_index;
    *p=(MlpParticle){
        .initial=b->initial_world,.offset=b->initial_local_offset,
        .world=mlp_add(b->initial_world,b->initial_local_offset),
        .speed=row ? (MfxVec3){400,200,400} : (MfxVec3){0,0,0},
        .direction=b->direction_radians,.tilt=b->tilt_radians,
        .lifetime=b->lifetime,.rotation_delay=b->initial_rotation_delay,
        .scale=1.0f,.frame_delay=mlp_authored_delay(row,0),.pattern=row,
        .bounce_limit=b->bounce_limit,.active=true,.birth_flip=b->system_flip_x,
        .art_flip=b->system_flip_x,.just_changed=true
    };
    o->ordered[o->count++]=i;
    return true;
}
static inline bool mlp_fetch_live_word(void *context,unsigned entry,MlfDrawSite site,
    unsigned sphere_attempt,uint32_t *word)
{
    MlpDueCtx *d=context;
    return d->next_word(d->rng,entry,site,sphere_attempt,word);
}
static inline void mlp_animator_tick(MlpParticle *p,float dt)
{
    static const unsigned counts[MLF_LIGHT_ENTRY_COUNT]={5,5,6,1,1,1};
    p->just_changed=false;
    if (p->animator_paused) return;
    bool prior_finished=p->animator_finished;
    p->animator_finished=false;
    p->frame_delay-=dt;
    if (p->frame_delay>=.00001f) return;
    p->frame_delay=0.0f;
    if (p->frame+1<counts[p->pattern]) {
        p->frame_time+=mlp_authored_delay(p->pattern,p->frame);
        ++p->frame;
        p->just_changed=true;
    } else if (p->pattern<3) {
        p->frame_time+=mlp_authored_delay(p->pattern,p->frame);
        p->animator_paused=true;
        p->animator_finished=true;
    } else if (prior_finished) {
        p->frame=0; p->frame_time=0.0f; p->just_changed=true;
    } else p->animator_finished=true;
    if (p->just_changed) p->frame_delay=mlp_authored_delay(p->pattern,p->frame);
}
/* True means owner must Release and RemoveAt on this very stock tick. */
static inline bool mlp_particle_tick(MlpParticle *p,float dt,MfxVec3 passive,bool live_flip)
{
    p->art_flip=live_flip;
    p->age+=dt;
    if (p->age>=p->lifetime) p->pending_end=true;
    p->accel_delay-=dt;
    if (p->pattern && p->accel_delay<=0.0f) {
        p->speed.x=mlp_update_speed(p->speed.x,600.0f,400.0f,dt);
        p->speed.y=mlp_update_speed(p->speed.y,300.0f,200.0f,dt);
        p->speed.z=mlp_update_speed(p->speed.z,600.0f,400.0f,dt);
    }
    p->scale_delay-=dt;
    float dx=(float)cos((double)p->direction),dy=(float)sin((double)p->direction);
    if (fabsf(dx)<1e-7f) dx=0.0f;
    if (fabsf(dy)<1e-7f) dy=0.0f;
    double inc=(double)p->tilt+1.5707963267948966;
    if (fabs(inc)<(double)1e-7f) inc=0.0;
    float s=(float)sin(inc),z=-(float)cos(inc);
    MfxVec3 direction={dx*s,dy*s,z};
    float sx=p->birth_flip ? -p->speed.x : p->speed.x;
    /* Source adds angularSpeed*dt here; all six Start/EndAngularSpeed zero. */
    p->direction+=0.0f*dt; p->tilt+=0.0f*dt;
    /* Keep GravitySpeed+0 operation and passive as a second offset addition. */
    p->offset=mlp_add(p->offset,(MfxVec3){(sx*direction.x+0.0f)*dt,
        (p->speed.y*direction.y+0.0f)*dt,(p->speed.z*direction.z+0.0f)*dt});
    p->offset=mlp_add(p->offset,(MfxVec3){passive.x*dt,passive.y*dt,passive.z*dt});
    p->world=mlp_add(p->initial,p->offset);
    mlp_animator_tick(p,dt);
    bool release=p->pending_end;
    if (!release&&p->animator_finished) {
        ++p->idle_loops;
        if (p->pattern<3) p->pending_end=true;
    }
    p->x=p->world.x;
    p->y=p->world.y-p->world.z;
    return release;
}
/* This is ONLY actual ordinary ParticleSystemInstance/ParticleSystem tick:
 * not menu pause, scene freeze-frame substitute, draw cadence or replay frame.
 * Caller initializes owner with {.pool=&one_shared_pool}. Copy actual passive
 * system speed before a due tick if upstream supplied one. */
static inline bool mlp_light_instance_tick(MlpOwner *o,const MlfLive *live,
    float dt,bool subsystem_paused,MlfSharedRaw raw,void *rng)
{
    if (!o||!o->pool||!live||!raw||o->poisoned||
        !isfinite(dt)||dt<0.0f||!isfinite(o->instance_age+dt)||
        !mlp_finite_vec(o->passive_speed)||
        live->instance_stopped||live->pattern_stopped) return false;
    o->instance_age+=dt;
    if (!o->started) { mlf_init(&o->emitter); o->started=true; }
    if (subsystem_paused) return true;
    MlpDueCtx ctx={o,raw,rng};
    if (!o->emitter.should_release &&
        !mlf_tick(&o->emitter,live,dt,mlp_fetch_live_word,mlp_accept_prepared,&ctx)) {
        o->poisoned=true; return false;
    }
    for (unsigned n=o->count;n>0;--n) {
        unsigned j=n-1;
        MlpParticle *p=o->pool->slots+o->ordered[j];
        if (p->active&&!mlp_particle_tick(p,dt,o->passive_speed,live->system_flip_x))
            continue;
        *p=(MlpParticle){0};
        for (unsigned k=j+1;k<o->count;++k) o->ordered[k-1]=o->ordered[k];
        --o->count;
    }
    o->passive_speed=(MfxVec3){0,0,0};
    if (o->emitter.should_release&&!o->count) o->finished=true;
    return true;
}
static inline bool mlp_draw_identity(const MlpOwner *o,unsigned i,MlpDrawIdentity *out)
{
    if (!o||!out||!o->pool||o->poisoned||i>=o->count) return false;
    const MlpParticle *p=o->pool->slots+o->ordered[i];
    if (!p->active||p->pattern>=MLF_LIGHT_ENTRY_COUNT) return false;
    const MfxLightPattern *f=&mfx_light_patterns[p->pattern];
    *out=(MlpDrawIdentity){f->animation_path,f->idle_clip,p->frame,
        p->x,p->y,p->world.y,p->scale,p->rotation,p->art_flip};
    return true;
}
#endif
