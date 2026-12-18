#include "solo_world_order.h"

#include <math.h>

static const float frame_step=0.01666666753590107f;

static bool call(MarvelWorldDispatch phase, void *ctx, MarvelWorldPhase p, float dt)
{
    return phase(ctx,p,dt);
}

bool marvel_fixed_clock_update(MarvelFixedClock *clock, float elapsed,
                               MarvelWorldDispatch phase, void *ctx)
{
    float clamped;
    if (!clock || !phase || !isfinite(elapsed) || elapsed<0.0f ||
        !isfinite(clock->accumulator) || clock->accumulator<0.0f ||
        clock->accumulator>=frame_step)
        return false;
    clamped=fminf(elapsed,.05f);
    clock->accumulator+=clamped;
    if (!call(phase,ctx,MARVEL_FRAME_RENDER_CLOCK,clamped) ||
        !call(phase,ctx,MARVEL_FRAME_SAVES,elapsed) ||
        !call(phase,ctx,MARVEL_FRAME_ACHIEVEMENTS,elapsed) ||
        !call(phase,ctx,MARVEL_FRAME_FOCUS,clamped) ||
        !call(phase,ctx,MARVEL_FRAME_UNCHANGED,clamped))
        return false;
    while (clock->accumulator>=frame_step) {
        if (!call(phase,ctx,MARVEL_FRAME_CHANGED,frame_step) ||
            !call(phase,ctx,MARVEL_FIXED_INPUT_DEVICES,frame_step) ||
            !call(phase,ctx,MARVEL_FIXED_INPUT_ACTIONS,frame_step) ||
            !call(phase,ctx,MARVEL_FIXED_CONTEXT_MANAGER,frame_step))
            return false;
        clock->accumulator-=frame_step;
        if (!call(phase,ctx,MARVEL_FIXED_PLATFORM,frame_step) ||
            !call(phase,ctx,MARVEL_FIXED_PLAYER_MANAGER,frame_step))
            return false;
    }
    return call(phase,ctx,MARVEL_FRAME_STORE,clamped) &&
           call(phase,ctx,MARVEL_FRAME_AUDIO,clamped) &&
           call(phase,ctx,MARVEL_FRAME_NETWORK_PUMP,clamped) &&
           call(phase,ctx,MARVEL_FRAME_GAME_INFO,clamped);
}

bool marvel_game_object_layer_tick(MarvelWorldDispatch p,void *ctx,float dt)
{
    if (!p || !isfinite(dt) || dt<0.0f)
        return false;
    return call(p,ctx,MARVEL_LAYER_INITIALIZE_AND_LOAD,dt) &&
           call(p,ctx,MARVEL_LAYER_CAPTURE_TICK_ORDER,dt) &&
           call(p,ctx,MARVEL_LAYER_PRE_TICK_CAPTURED,dt) &&
           call(p,ctx,MARVEL_LAYER_TICK_CAPTURED,dt);
}

static bool read_scene(const MarvelSoloSceneOps *ops, void *ctx, MarvelSceneClocks *s)
{
    return ops->read(ctx,s) && !s->joining_or_networked &&
           isfinite(s->speed_ratio) && s->speed_ratio>0.0f &&
           isfinite(s->freeze_remaining);
}

static bool physical_and_attack(MarvelWorldDispatch p,void *ctx,float dt)
{
    return call(p,ctx,MARVEL_BODY_CAPTURE_CACHE,dt) &&
           call(p,ctx,MARVEL_BODY_TICK_ALL,dt) &&
           call(p,ctx,MARVEL_BODY_TEST_CAMERA,dt) &&
           call(p,ctx,MARVEL_BODY_TEST_PLAYFIELD_FIRST,dt) &&
           call(p,ctx,MARVEL_BODY_TICK_LINKS,dt) &&
           call(p,ctx,MARVEL_BODY_TEST_PAIRS,dt) &&
           call(p,ctx,MARVEL_BODY_TEST_PLAYFIELD_AGAIN,dt) &&
           call(p,ctx,MARVEL_BODY_TICK_FALLTHROUGH,dt) &&
           call(p,ctx,MARVEL_BODY_SYNC_LINKED_OWNERS,dt) &&
           call(p,ctx,MARVEL_BODY_POST_TICK_ALL,dt) &&
           call(p,ctx,MARVEL_ATTACK_VISIT_LIVE_BOXES,dt);
}

bool marvel_solo_scene_tick(const MarvelSoloSceneOps *ops,void *ctx,float raw_dt)
{
    MarvelSceneClocks f;
    MarvelWorldDispatch p;
    bool ready;
    float dt;
    if (!ops || !ops->phase || !ops->read || !ops->write_freeze ||
        ops->local_seats!=1 || !isfinite(raw_dt) || raw_dt<0.0f)
        return false;
    p=ops->phase;
    if (!call(p,ctx,MARVEL_SCENE_RESET_CACHE_AND_RESET_FLAG,raw_dt) ||
        !read_scene(ops,ctx,&f))
        return false;
    if (!f.paused && f.freeze_remaining>0.0f) {
        if (!ops->write_freeze(ctx,f.freeze_remaining-raw_dt) ||
            !call(p,ctx,MARVEL_SCENE_FREEZE_AUDIO_ON,raw_dt) ||
            !read_scene(ops,ctx,&f))
            return false;
        if (!f.paused && f.has_playfield && !call(p,ctx,MARVEL_SCENE_FREEZE_ONLY_LAYERS,raw_dt))
            return false;
        if (!read_scene(ops,ctx,&f))
            return false;
        return !f.freeze_hud_opt_in || call(p,ctx,MARVEL_SCENE_FREEZE_ONLY_HUD,raw_dt);
    }
    dt=raw_dt*f.speed_ratio;
    if (!isfinite(dt) ||
        !call(p,ctx,MARVEL_SCENE_FREEZE_AUDIO_OFF,raw_dt) ||
        !call(p,ctx,MARVEL_SCENE_CONTEXT,dt) ||
        !call(p,ctx,MARVEL_SCENE_TEST_READY,dt) ||
        !read_scene(ops,ctx,&f))
        return false;
    ready=f.ready;
    if (!f.paused) {
        if (f.has_playfield && !call(p,ctx,MARVEL_SCENE_PLAYFIELD_TICK,dt))
            return false;
        if (!read_scene(ops,ctx,&f))
            return false;
        if (ready && f.active && !physical_and_attack(p,ctx,dt))
            return false;
    } else if (!call(p,ctx,MARVEL_SCENE_PAUSED_CAMERA_HUD,dt))
        return false;
    if (!call(p,ctx,MARVEL_SCENE_HUD,dt) ||
        !call(p,ctx,MARVEL_SCENE_LATCH_TILE_FREEZE,dt) ||
        !read_scene(ops,ctx,&f))
        return false;
    if (ready && !f.paused && f.has_playfield &&
        !call(p,ctx,MARVEL_SCENE_PLAYFIELD_POST_TICK,dt))
        return false;
    if (!read_scene(ops,ctx,&f))
        return false;
    /* An actual forced camera reset is out of scope: don't silently skip it. */
    if (dt>0.0f && f.camera_force_reset)
        return false;
    if (dt>0.0f && !f.paused && !call(p,ctx,MARVEL_SCENE_CAMERA_UPDATE_POSITION,dt))
        return false;
    if (!read_scene(ops,ctx,&f))
        return false;
    return (f.paused || call(p,ctx,MARVEL_SCENE_DAMAGE_DISPLAY,dt)) &&
           call(p,ctx,MARVEL_SCENE_REFRESH_CAMERA_VIEWS,dt) &&
           call(p,ctx,MARVEL_SCENE_SPAWN_AND_PRUNE_PLAYERS,dt) &&
           call(p,ctx,MARVEL_SCENE_CUTSCENE_LOCK_CLEANUP,dt) &&
           call(p,ctx,MARVEL_SCENE_CUTSCENE_LOCK_FAILSAFE,dt) &&
           call(p,ctx,MARVEL_SCENE_APPLY_REQUESTED_RESET,dt) &&
           call(p,ctx,MARVEL_SCENE_INFO_POST_TICK,dt);
}

void marvel_light_buffer_update(MarvelLightBuffer *s,float dt,float ttl_on_edge,
                                float live_scene_freeze,bool cutscene_locked,
                                bool controller,bool edge,bool triggered)
{
    if (!s) return;
    if (cutscene_locked) {
        s->ttl=0.0f;
        return;
    }
    if (live_scene_freeze<=0.0f)
        s->ttl-=dt;
    if (!controller)
        return;
    if (edge) {
        s->ttl=ttl_on_edge;
        s->hold+=dt;
        s->force_release_hold=false;
    } else if (triggered && !s->force_release_hold)
        s->hold+=dt;
    else if (s->hold>0.0f)
        s->hold=0.0f;
    if (!triggered)
        s->force_release_hold=false;
}

void marvel_ground_history_tick(float *clock,float dt,bool enabled,float contact_z,
                                 bool fall_through,float vz)
{
    if (!clock || !enabled) return;
    if (contact_z<0.0f && !fall_through && vz<=0.0f)
        *clock=0.0f;
    else
        *clock+=dt;
}

bool marvel_ground_history_is_on(float clock,bool enabled,float vz)
{
    return clock<=.029999999329447746f && (!enabled || vz<=0.0f);
}

unsigned marvel_actor_freeze_start(MarvelActorFreeze *s,float duration,bool bypass_ignore,
                                  bool has_body,bool clip_limits,bool frame_allowed)
{
    unsigned out;
    if (!s) return 0;
    /* Freezable.StartFreeze sets this before the immunity timer branch. */
    s->just_started=true;
    if (s->ignore_remaining>0.0f && !bypass_ignore)
        return 0;
    s->remaining=duration;
    s->ignore_remaining=duration*2.0f;
    out=MARVEL_FREEZE_ACCEPTED;
    if (clip_limits && !frame_allowed)
        s->wait_for_frame=true;
    else
        out|=MARVEL_FREEZE_ART_PAUSE;
    if (has_body)
        out|=MARVEL_FREEZE_MOTION_OFF;
    return out;
}

unsigned marvel_actor_freeze_tick(MarvelActorFreeze *s,float dt,bool has_body,
                                 bool clip_limits,bool frame_allowed)
{
    unsigned out=0;
    if (!s) return out;
    s->just_started=false;
    if (s->remaining>0.0f) {
        s->remaining-=dt;
        if (s->remaining<=0.0f) {
            s->remaining=0.0f;
            s->wait_for_frame=false;
            out|=MARVEL_FREEZE_ART_RESUME;
            if (has_body)
                out|=MARVEL_FREEZE_MOTION_ON;
        }
    }
    if (s->ignore_remaining>0.0f)
        s->ignore_remaining-=dt;
    if (s->wait_for_frame && (frame_allowed || !clip_limits)) {
        s->wait_for_frame=false;
        out|=MARVEL_FREEZE_ART_PAUSE;
    }
    return out;
}

bool marvel_actor_freeze_can_hit_new_victim(const MarvelActorFreeze *s)
{
    return s && (s->remaining<=0.0f || s->just_started);
}
