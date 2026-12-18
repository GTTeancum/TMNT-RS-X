#ifndef OPENING_LIGHT_EMITTER_RNG_H
#define OPENING_LIGHT_EMITTER_RNG_H
#include "opening_neutral_hitfx.h"

enum { MLF_LIGHT_ENTRY_COUNT=6 };
typedef enum {
    MLF_CHANCE,MLF_DIRECTION,MLF_TILT,MLF_SIGN,
    MLF_SPHERE_RADIUS,MLF_SPHERE_AZIMUTH,MLF_SPHERE_POLAR,
    MLF_SPEED_RATIO,MLF_ROTATION_DELAY,MLF_BOUNCE_LIMIT,MLF_LIFETIME,MLF_INTERVAL
} MlfDrawSite;
typedef bool (*MlfSharedRaw)(void *,unsigned entry,MlfDrawSite site,
    unsigned sphere_attempt,uint32_t *shared_word);
typedef struct {
    unsigned pattern_index,attempt_index,sphere_attempts;
    MfxVec3 initial_world,initial_local_offset;
    float direction_radians,tilt_radians,speed_ratio,initial_rotation_delay,lifetime;
    float last_sphere_radius_unit,last_sphere_azimuth,last_sphere_polar;
    int bounce_limit;
    bool system_flip_x;
} MlfPreparedParticle;
typedef bool (*MlfPrepareStockParticle)(void *,const MlfPreparedParticle *);

typedef struct {
    float timer;
    unsigned attempt_count;
    bool ended,has_last_spawn_offset;
} MlfEntry;
typedef struct {
    MlfEntry entry[MLF_LIGHT_ENTRY_COUNT];
    float age;
    bool should_release,poisoned;
} MlfEmitter;
typedef struct {
    MfxVec3 current_system_world;
    float system_direction_offset,system_tilt_offset;
    bool system_flip_x;
    bool instance_stopped,pattern_stopped;
} MlfLive;

static inline void mlf_init(MlfEmitter *e)
{
    if (!e) return;
    *e=(MlfEmitter){0};
    for (unsigned i=0;i<MLF_LIGHT_ENTRY_COUNT;++i)
        e->entry[i].timer=mfx_light_patterns[i].start_delay;
}
static inline bool mlf_raw_unit(MlfSharedRaw raw,void *ctx,unsigned i,
    MlfDrawSite site,unsigned attempt,double *value)
{
    uint32_t word;
    if (!raw(ctx,i,site,attempt,&word)) return false;
    *value=(double)word*2.3283064365386962890625e-10;
    return true;
}
static inline bool mlf_float_range(MlfSharedRaw raw,void *ctx,unsigned i,
    MlfDrawSite site,float lo,float hi,float *value)
{
    double u;
    if (!mlf_raw_unit(raw,ctx,i,site,0,&u)) return false;
    const volatile float slope=(float)u*(hi-lo);
    *value=slope+lo;
    return true;
}
static inline bool mlf_prepared_sample(MlfSharedRaw raw,void *ctx,unsigned i,
    const MlfEntry *entry,const MlfLive *live,MlfPreparedParticle *out)
{
    const MfxLightPattern *desc=&mfx_light_patterns[i];
    const float k=.01745329238474369f;
    const double pi=3.141592653589793;
    MlfPreparedParticle p={0};
    float dir,tilt;
    double v;
    p.pattern_index=i; p.attempt_index=entry->attempt_count;
    p.initial_world=live->current_system_world;
    p.system_flip_x=live->system_flip_x;
    if (!mlf_float_range(raw,ctx,i,MLF_DIRECTION,10.0f*k,360.0f*k,&dir) ||
        !mlf_float_range(raw,ctx,i,MLF_TILT,0.0f,0.0f,&tilt) ||
        !mlf_raw_unit(raw,ctx,i,MLF_SIGN,0,&v)) return false;
    float sign=v<.5 ? -1.0f : 1.0f;
    p.direction_radians=live->system_direction_offset+dir*sign;
    p.tilt_radians=live->system_tilt_offset+tilt*sign;
    p.sphere_attempts=entry->has_last_spawn_offset ? 10u : 1u;
    for (unsigned j=0;j<p.sphere_attempts;++j) {
        if (!mlf_raw_unit(raw,ctx,i,MLF_SPHERE_RADIUS,j,&v)) return false;
        p.last_sphere_radius_unit=(float)v;
        if (!mlf_raw_unit(raw,ctx,i,MLF_SPHERE_AZIMUTH,j,&v)) return false;
        p.last_sphere_azimuth=(float)((v*pi)*2.0);
        if (!mlf_raw_unit(raw,ctx,i,MLF_SPHERE_POLAR,j,&v)) return false;
        p.last_sphere_polar=(float)((v*pi)*2.0);
    }
    /* All scoped Sphere extents are zero. Above words must still be taken. */
    if (!mlf_float_range(raw,ctx,i,MLF_SPEED_RATIO,1.0f,1.0f,&p.speed_ratio) ||
        !mlf_float_range(raw,ctx,i,MLF_ROTATION_DELAY,0.0f,.5f,&p.initial_rotation_delay) ||
        !mlf_raw_unit(raw,ctx,i,MLF_BOUNCE_LIMIT,0,&v)) return false;
    p.bounce_limit=1+(int)(3.0*v); /* inclusive 1..3 -> Next(1,4) */
    if (!mlf_float_range(raw,ctx,i,MLF_LIFETIME,desc->lifetime_min,desc->lifetime_max,&p.lifetime))
        return false;
    *out=p;
    return true;
}

/* Call only from authoritative ordinary ParticleEmitter.Tick; global freeze
 * and menu pause are gates upstream, as is ParticleSystem.Paused. */
static inline bool mlf_tick(MlfEmitter *e,const MlfLive *live,float dt,
    MlfSharedRaw raw,MlfPrepareStockParticle spawn,void *ctx)
{
    if (!e || !live || !raw || !spawn || e->poisoned || !isfinite(dt) || dt<0 ||
        !isfinite(e->age+dt) ||
        !isfinite(live->current_system_world.x) || !isfinite(live->current_system_world.y) ||
        !isfinite(live->current_system_world.z) || !isfinite(live->system_direction_offset) ||
        !isfinite(live->system_tilt_offset)) return false;
    if (e->should_release) return true;
    if (live->instance_stopped || live->pattern_stopped) {
        e->should_release=true;
        return true;
    }
    e->age+=dt;
    /* Both authored emitter-level delays are zero. */
    for (unsigned i=0;i<MLF_LIGHT_ENTRY_COUNT;++i) {
        MlfEntry *entry=&e->entry[i];
        const MfxLightPattern *desc=&mfx_light_patterns[i];
        if (entry->ended) continue;
        entry->timer-=dt;
        if (entry->timer>0.0f) continue;
        bool pass=true;
        if (desc->spawn_chance<1.0f) {
            double roll;
            if (!mlf_raw_unit(raw,ctx,i,MLF_CHANCE,0,&roll)) goto failed;
            pass=roll<=(double)desc->spawn_chance;
        }
        if (pass) {
            MlfPreparedParticle p;
            if (!mlf_prepared_sample(raw,ctx,i,entry,live,&p) || !spawn(ctx,&p)) goto failed;
            entry->has_last_spawn_offset=true;
        }
        /* OffsetStep is (0,0,0) for all six scoped rows. */
        ++entry->attempt_count;
        if (entry->attempt_count>=desc->max_loops) entry->ended=true;
        float interval;
        /* Looping emitter always draws interval, including failed chance,
         * ended by terminal attempt, and authored zero-width bounds. */
        if (!mlf_float_range(raw,ctx,i,MLF_INTERVAL,desc->spawn_interval_min,
                             desc->spawn_interval_max,&interval)) goto failed;
        entry->timer+=interval; /* preserves debt, no extra due loop */
    }
    for (unsigned i=0;i<MLF_LIGHT_ENTRY_COUNT;++i)
        if (!e->entry[i].ended) return true;
    e->should_release=true;
    return true;
failed:
    e->poisoned=true; /* not retryable: some shared words may be consumed */
    return false;
}
#endif
