#ifndef OPENING_FLASH_OWNER_STATE_H
#define OPENING_FLASH_OWNER_STATE_H
#include "opening_indexed_flash_draw.h"

enum { MFO_MAX_COLORS=4096 };
typedef enum { MFO_ONCE,MFO_HOLD,MFO_LOOP } MfoLoop;
typedef enum { MFO_ERROR=-1,MFO_NOT_STARTED=0,MFO_STARTED=1 } MfoBegin;
typedef enum { MFO_ROOT_PLAYER,MFO_ROOT_ORDINARY_ENEMY } MfoActor;
typedef struct {
    uintptr_t identity; const McsColor *colors;
    unsigned count; float delay;
    MifMode mode;
} MfoAnimation;
typedef struct {
    uintptr_t owner;
    uint64_t epoch;
    const MfoAnimation *sequence;
    float timer,duration,interval,visible_time;
    McsColor fixed_color;
    MifMode fixed_mode;
    MfoLoop loop;
    MfoActor actor;
    bool active,interruptible,has_fixed;
} MfoFlash;
typedef struct {
    McsColor pre,start,flash_end,dim_start,dim_end;
    float start_duration,blend_duration,hold_duration,end_duration,dim_fade;
    int32_t start_steps,blend_steps,end_steps;
} MfoDeathSettings;

static inline float mfo_f32(float v) { const volatile float f=v;return f; }
static inline float mfo_clamp01(float v) { return v<0.f?0.f:v>1.f?1.f:v; }
static inline double mfo_even(double v)
{
    double f=floor(v),d=v-f;
    return d>.5||(d==.5&&fmod(f,2.0)!=0.0)?f+1.0:f;
}
static inline float mfo_fraction(float f,int32_t steps)
{
    const float d=(float)(steps>1?steps:1);
    const double one_decimal=mfo_even((double)mfo_f32(f*d)*10.0)/10.0;
    return mfo_f32((float)one_decimal/d);
}
static inline uint8_t mfo_lerp8(uint8_t a,uint8_t b,float f)
{
    const float delta=(float)b-(float)a, part=mfo_f32(delta*f);
    float value=mfo_f32((float)a+part);
    if (value<0.f) value=0.f;
    if (value>255.f) value=255.f;
    return (uint8_t)value;
}
static inline McsColor mfo_lerp(McsColor a,McsColor b,float r)
{
    const float f=mfo_clamp01(r);
    return (McsColor){mfo_lerp8(a.r,b.r,f),mfo_lerp8(a.g,b.g,f),
                      mfo_lerp8(a.b,b.b,f),mfo_lerp8(a.a,b.a,f)};
}
static inline bool mfo_count(float seconds,unsigned *n)
{
    if (!n||!isfinite(seconds)||seconds<0.f) return false;
    const double frames=ceil((double)mfo_f32(seconds/.01f));
    if (frames>MFO_MAX_COLORS) return false;
    *n=(unsigned)frames;return true;
}
/* Exact scoped GameLoaded death mode/one-repeat path. Array/identity are
 * caller-owned and outlive every Enemy.Hold reference to this animation. */
static inline bool mfo_build_enemy_death(const MfoDeathSettings *s,uintptr_t identity,
    McsColor *colors,unsigned cap,MfoAnimation *out)
{
    if (!s||!identity||!colors||!out||!isfinite(s->start_duration)||
        !isfinite(s->blend_duration)||!isfinite(s->hold_duration)||
        !isfinite(s->end_duration)||!isfinite(s->dim_fade)) return false;
    const float start=fmaxf(s->start_duration,0.f),blend=fmaxf(s->blend_duration,0.f),
        hold=fmaxf(s->hold_duration,0.f),end=fmaxf(s->end_duration,0.f),
        fade=fmaxf(s->dim_fade,0.f);
    const float before_end=mfo_f32(mfo_f32(start+blend)+hold);
    unsigned smooth,dim;
    if (!mfo_count(mfo_f32(before_end+end),&smooth)||!mfo_count(fade,&dim)||
        smooth+dim==0||smooth+dim>MFO_MAX_COLORS||smooth+dim>cap) return false;
    for (unsigned i=0;i<smooth;++i) {
        const float t=mfo_f32((float)i*.01f);
        McsColor c;
        if (t<start) {
            const float f=start==0.f?1.f:mfo_fraction(mfo_clamp01(mfo_f32(t/start)),s->start_steps);
            c=mfo_lerp(s->pre,s->start,f);
        } else if (t<before_end) {
            const float f=blend==0.f?1.f:mfo_fraction(
                mfo_clamp01(mfo_f32(mfo_f32(t-start)/blend)),s->blend_steps);
            c=mfo_lerp(s->start,s->flash_end,f);
        } else {
            float f=1.f;
            if (end!=0.f&&i+1<smooth) {
                const float elapsed=mfo_f32(mfo_f32(mfo_f32(t-start)-blend)-hold);
                f=mfo_fraction(mfo_f32(fmodf(elapsed,end)/end),s->end_steps);
            }
            c=mfo_lerp(s->flash_end,s->dim_start,f);
        }
        colors[i]=c;
    }
    for (unsigned i=0;i<dim;++i) {
        const float t=mfo_f32((float)i*.01f);
        const float f=fade==0.f?0.f:mfo_clamp01(mfo_f32(t/fade));
        colors[smooth+i]=mfo_lerp(s->dim_start,s->dim_end,f);
    }
    *out=(MfoAnimation){identity,colors,smooth+dim,.01f,MIF_ALPHA_BLEND};return true;
}
static inline bool mfo_valid_owner(const MfoFlash *f,uintptr_t owner,uint64_t epoch)
{ return f&&owner&&epoch&&f->owner==owner&&f->epoch==epoch; }
static inline void mfo_stop(MfoFlash *f)
{
    /* Native Stop leaves interval/loop/duration members alone. */
    f->interruptible=true;f->active=false;f->sequence=NULL;f->has_fixed=false;f->timer=0.f;
}
static inline bool mfo_bind(MfoFlash *f,uintptr_t owner,uint64_t epoch,MfoActor actor)
{
    if (!f||!owner||!epoch||(actor!=MFO_ROOT_PLAYER&&actor!=MFO_ROOT_ORDINARY_ENEMY)) return false;
    *f=(MfoFlash){.owner=owner,.epoch=epoch,.actor=actor};return true; /* ctor, not Reset */
}
static inline bool mfo_sequence_ok(const MfoAnimation *a)
{
    return a&&a->identity&&a->colors&&a->count&&a->count<=MFO_MAX_COLORS&&
        isfinite(a->delay)&&a->delay>0.f&&a->mode>=MIF_FLASH&&a->mode<=MIF_ALPHA_BLEND;
}
static inline MfoBegin mfo_start_sequence(MfoFlash *f,const MfoAnimation *a,MfoLoop loop)
{
    if (!f||!mfo_sequence_ok(a)||loop<MFO_ONCE||loop>MFO_LOOP) return MFO_ERROR;
    if (!f->interruptible) return MFO_NOT_STARTED;
    float duration=loop==MFO_LOOP?0.f:mfo_f32(a->delay*(float)a->count);
    if (!isfinite(duration)) return MFO_ERROR;
    f->active=true;f->sequence=a;f->has_fixed=false;f->timer=0.f;f->loop=loop;
    f->duration=duration;return MFO_STARTED;
}
static inline MfoBegin mfo_start_fixed(MfoFlash *f,MifMode mode,McsColor c,
    bool has_duration,float duration,bool has_interval,float interval,
    bool has_visible,float visible)
{
    if (!f||mode<MIF_FLASH||mode>MIF_ALPHA_BLEND||(has_duration&&!isfinite(duration))||
        (has_interval&&(!isfinite(interval)||interval<0.f))||
        (has_visible&&(!isfinite(visible)||visible<0.f))) return MFO_ERROR;
    if (!f->interruptible) return MFO_NOT_STARTED;
    f->active=true;f->sequence=NULL;f->has_fixed=true;f->timer=0.f;
    f->fixed_mode=mode;f->fixed_color=c;
    f->duration=has_duration?duration:0.f;f->loop=f->duration>0.f?MFO_ONCE:MFO_LOOP;
    f->interval=has_interval?interval:0.f;
    f->visible_time=has_visible?visible:mfo_f32(f->interval/2.f);
    return MFO_STARTED;
}
static inline bool mfo_tick_at_character(MfoFlash *f,uintptr_t owner,uint64_t epoch,float dt)
{
    if (!mfo_valid_owner(f,owner,epoch)||!isfinite(dt)||dt<0.f) return false;
    if (!f->active) return true;
    if (f->loop==MFO_ONCE&&f->timer>=f->duration) { mfo_stop(f);return true; }
    float next=mfo_f32(f->timer+dt);
    if (!isfinite(next)) return false;
    f->timer=next;return true;
}
static inline bool mfo_uniform_snapshot(const MfoFlash *f,uintptr_t owner,uint64_t epoch,
    MifSelected *gate)
{
    if (!mfo_valid_owner(f,owner,epoch)||!gate||gate->epoch!=epoch) return false;
    gate->active=f->active;gate->has_effective_color=false;
    if (!f->active) return true;
    if (f->sequence) {
        const MfoAnimation *a=f->sequence;
        if (!mfo_sequence_ok(a)) return false;
        const float raw=mfo_f32(f->timer/a->delay);
        if (!isfinite(raw)||raw<0.f||(double)raw>=(double)INT32_MAX+1.0) return false;
        uint32_t n=(uint32_t)raw;
        if (f->duration>0.f) { if (n>=a->count) n=a->count-1u; }
        else n%=a->count;
        gate->mode=a->mode;gate->color=a->colors[n];gate->has_effective_color=true;
    } else if (f->has_fixed&&(f->interval==0.f||fmodf(f->timer,f->interval)<f->visible_time)) {
        gate->mode=f->fixed_mode;gate->color=f->fixed_color;gate->has_effective_color=true;
    }
    return true;
}

typedef struct {
    bool has_result_ex,has_damage_info_ex,did_damage,has_attack,has_resolved_type;
    bool can_inflict_slowed,can_slow_color_flash;
} MfoSlowReceipt;
static inline bool mfo_slow_selected(MfoSlowReceipt r)
{
    return r.has_result_ex&&r.has_damage_info_ex&&r.did_damage&&r.has_attack&&
        r.has_resolved_type&&r.can_inflict_slowed&&r.can_slow_color_flash;
}
typedef enum { MFO_NO_ARMOR_FLASH,MFO_ARMOR,MFO_REINFORCED,MFO_REINFORCED_BREAK } MfoArmor;
static inline MfoArmor mfo_enemy_armor_selected(MfoActor actor,int32_t result,
                                              int32_t real_reinforced_hp)
{
    if (actor!=MFO_ROOT_ORDINARY_ENEMY) return MFO_NO_ARMOR_FLASH;
    if (result==3) return real_reinforced_hp>0?MFO_REINFORCED:MFO_ARMOR;
    return result==6?MFO_REINFORCED_BREAK:MFO_NO_ARMOR_FLASH;
}
/* Install these in the real Character wrapper's root/equipment/components
 * ordering; do not infer their necessity from root success when locked. */
typedef struct {
    void *ctx;
    bool (*follow_interruptible)(void *,bool);
    bool (*follow_sequence_start)(void *,const MfoAnimation *,MfoLoop);
} MfoFollowers;
static inline MfoBegin mfo_enemy_death_at_tick(MfoFlash *f,uintptr_t owner,uint64_t epoch,
    bool real_is_dead,bool actual_darken_on_death,const MfoAnimation *a,
    const MfoFollowers *followers)
{
    if (!mfo_valid_owner(f,owner,epoch)||f->actor!=MFO_ROOT_ORDINARY_ENEMY) return MFO_ERROR;
    if (!real_is_dead||!actual_darken_on_death) return MFO_NOT_STARTED;
    if (!mfo_sequence_ok(a)) return MFO_ERROR;
    if (f->sequence&&f->sequence->identity==a->identity) return MFO_NOT_STARTED;
    if (!followers||!followers->follow_interruptible||!followers->follow_sequence_start)
        return MFO_ERROR; /* genuine no-followers provider may be no-op */
    f->interruptible=true;
    if (!followers->follow_interruptible(followers->ctx,true)) return MFO_ERROR;
    if (mfo_start_sequence(f,a,MFO_HOLD)!=MFO_STARTED||
        !followers->follow_sequence_start(followers->ctx,a,MFO_HOLD)) return MFO_ERROR;
    f->interruptible=false;
    return followers->follow_interruptible(followers->ctx,false)?MFO_STARTED:MFO_ERROR;
}
#endif
