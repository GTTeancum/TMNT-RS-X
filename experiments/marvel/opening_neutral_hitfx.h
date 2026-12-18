#ifndef OPENING_NEUTRAL_HITFX_H
#define OPENING_NEUTRAL_HITFX_H
#include <stdbool.h>
#include <stdint.h>
#include <math.h>

typedef struct { int32_t x,y,width,height; } MfxRect;
typedef struct { float x,y,z; } MfxVec3;
typedef enum { MFX_INVALID=-1, MFX_SKIP=0, MFX_READY=1 } MfxResult;
typedef bool (*MfxSharedInt)(void *stock_rng,int32_t lo,
                             int32_t hi_inclusive,int32_t *choice);
typedef struct {
    const char *pooled_actor,*particle_project;
    MfxVec3 world;
    bool set_flip,flip_x;
} MfxLightHit;

static inline bool mfx_int_span(int64_t x)
{
    return x>=INT32_MIN && x<=INT32_MAX;
}

/* Source branch must already admit actual ordinary neutral melee.
 * This is placement/source carrier, not an effect object or fallback art. */
static inline MfxResult mfx_make_neutral_hit(bool admitted_neutral_melee,
    bool victim_bound,float victim_world_y,MfxRect overlap,MfxVec3 normal,
    MfxSharedInt choose,void *rng,MfxLightHit *out)
{
    if (!admitted_neutral_melee || !victim_bound) return MFX_SKIP;
    if (overlap.x==0 && overlap.y==0 && overlap.width==0 && overlap.height==0)
        return MFX_SKIP;
    if (!choose || !out || overlap.width<=0 || overlap.height<=0 ||
        !isfinite(victim_world_y) || !isfinite(normal.x) ||
        !isfinite(normal.y) || !isfinite(normal.z)) return MFX_INVALID;
    double vy=trunc((double)victim_world_y);
    if (vy<(double)INT32_MIN || vy>(double)INT32_MAX) return MFX_INVALID;
    int64_t right=(int64_t)overlap.x+overlap.width;
    int64_t top=(int64_t)vy-overlap.y-overlap.height;
    int64_t bottom=top+overlap.height;
    if (!mfx_int_span(right)||!mfx_int_span(top)||!mfx_int_span(bottom)) return MFX_INVALID;
    int32_t x,y;
    if (!choose(rng,overlap.x,(int32_t)right,&x) || x<overlap.x || x>right ||
        !choose(rng,(int32_t)top,(int32_t)bottom,&y) || y<top || y>bottom)
        return MFX_INVALID;
    bool axis=fabsf(normal.x)>fabsf(normal.y);
    *out=(MfxLightHit){"FX/ParticleHitLight","Particles/HitSparkLight01",
        {(float)x,victim_world_y+.1f,(float)y-.1f},axis,axis && normal.x<0.0f};
    return MFX_READY;
}

/* Authored data only, not resolved launch state or a guaranteed draw count. */
typedef struct {
    const char *animation_path,*idle_clip;
    float start_delay,spawn_chance,spawn_interval_min,spawn_interval_max;
    uint32_t max_loops;
    float lifetime_min,lifetime_max;
} MfxLightPattern;
static const MfxLightPattern mfx_light_patterns[]={
    {"Animations/FX/Hit/Hit","Hitspark1",0,1,.5f,.5f,1,5,5},
    {"Animations/Particles/Hitspark/Hitspark","Hitsparkparticles01",.0667f,.30f,0,0,3,.15f,.267f},
    {"Animations/Particles/Hitspark/Hitspark","Hitsparkparticles02",.0667f,.30f,0,0,3,.15f,.267f},
    {"Animations/Particles/Hitspark/Hitspark","Hitsparkparticles03",.0667f,.30f,0,0,3,.10f,.18f},
    {"Animations/Particles/Hitspark/Hitspark","Hitsparkparticles04",.0667f,.30f,0,0,3,.10f,.18f},
    {"Animations/Particles/Hitspark/Hitspark","Hitsparkparticles05",.0667f,.30f,0,0,3,.10f,.18f}
};

typedef enum { MFX_WORLD_TICK, MFX_GLOBAL_FREEZE_TICK, MFX_SCENE_PAUSED } MfxScenePhase;
typedef struct { float time_alive,owner_time_cap; } MfxClock;
typedef void (*MfxStopEmitters)(void *);
typedef bool (*MfxSystemTick)(void *,float dt);

/* Wrapper time order. The actual system callback handles first-start before
 * its own pause gate; caller still owns current FX registration/render state. */
static inline bool mfx_system_instance_step(MfxClock *clock,MfxScenePhase phase,float dt,
    MfxStopEmitters stop,MfxSystemTick tick,void *ctx)
{
    if (!clock || !tick || !isfinite(dt) || dt<0.0f ||
        !isfinite(clock->time_alive) || !isfinite(clock->owner_time_cap) ||
        (phase!=MFX_WORLD_TICK && phase!=MFX_GLOBAL_FREEZE_TICK && phase!=MFX_SCENE_PAUSED))
        return false;
    if (phase!=MFX_WORLD_TICK) return true;
    float before=clock->time_alive,next=before+dt;
    if (!isfinite(next)) return false;
    bool cross=clock->owner_time_cap>0.0f && next>=clock->owner_time_cap
              && before<clock->owner_time_cap;
    if (cross && !stop) return false;
    clock->time_alive=next;
    if (cross) stop(ctx);
    return tick(ctx,dt);
}

static inline float mfx_particle_priority(float base,bool field_3d,
    float world_y,float playfield_height,float step)
{
    if (!field_3d) return base;
    float y=world_y/playfield_height;
    if (y<0.0f) y=0.0f;
    if (y>1.0f) y=1.0f;
    return base+(.5f-y/2.0f)*step;
}
#endif
