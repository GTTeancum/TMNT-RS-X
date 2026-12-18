#ifndef OPENING_AUDIO_CUES_H
#define OPENING_AUDIO_CUES_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <math.h>

typedef enum { MCA_INTRO, MCA_CROWD, MCA_TROUBLE, MCA_CITY } McaScope;
typedef struct { McaScope scope; unsigned action; const char *cue; } McaBinding;
static const McaBinding mca_bindings[]={
    {MCA_INTRO,4,"IGC/Lvl01/Intro"},
    {MCA_INTRO,8,"VO/Bosses/Beetle/01_PerfectCover"},
    {MCA_CROWD,0,"IGC/Lvl01/CrowdIntro"},
    {MCA_TROUBLE,0,"VO/Players/Spiderman/Nar/01_DontNeedSpiderSense"},
    {MCA_TROUBLE,2,"VO/Players/Nova/Nar/01_WatchOut"},
    {MCA_CITY,0,"VO/Players/SilverSurfer/Enviro/01_TheCity"}
};
typedef enum { MCA_UNSUPPORTED=-1,MCA_WAIT=0,MCA_READY=1 } McaReadiness;
typedef bool (*McaProbeInitialized)(void *,bool *actual_initialized);
static inline McaReadiness mca_poll_idle_audio(void *ctx,McaProbeInitialized probe)
{
    bool ready;
    if (!probe||!probe(ctx,&ready)) return MCA_UNSUPPORTED;
    return ready ? MCA_READY : MCA_WAIT;
}

/* Shared by all requests for the same real registered event. These fields
 * are populated from live SoundEventInstance/owned metadata, not cue-name
 * heuristics. No separate event object per cutscene. */
typedef struct {
    int registered_id;
    const char *name;
    bool loop,music,paused_on_start;
    bool has_observed_length_result,length_query_succeeded;
    int32_t length_ms;
    float chance,cooldown,cooldown_timer;
    bool touched,poisoned;
    bool has_observed_bubble_binding;
    const char *bubble_loc; /* null when live LocID is invalid */
    uintptr_t resolved_character;
} McaEvent;
typedef struct { bool backend_query_succeeded; int native_state; } McaPlayback;
typedef struct {
    void *ctx;
    bool (*resolve_sfx)(void *,const char *,int *); /* true/-1 = actual missing */
    bool (*event_for_index)(void *,int,McaEvent **);
    bool (*observe_playback)(void *,int,McaPlayback *);
    /* true means reached actual backend, not FMOD-OK status. */
    bool (*set_paused)(void *,int,bool);
    bool (*request_start)(void *,int);
    bool (*stop_mode0)(void *,int);
    bool (*send_25)(void *,const char *);
    bool (*send_29)(void *,uintptr_t,const char *,const char *,float);
    bool (*register_cutscene_loop)(void *,int);
} McaOps;

static inline bool mca_state(const McaOps *o,int id,int native_state,bool *out)
{
    McaPlayback p;
    if (!o||!out||!o->observe_playback||!o->observe_playback(o->ctx,id,&p)) return false;
    *out=p.backend_query_succeeded&&p.native_state==native_state;
    return true;
}
static inline bool mca_authored_duration(const McaEvent *e,float *seconds)
{
    if (!e||!seconds||!e->has_observed_length_result||
        (e->length_query_succeeded&&e->length_ms<0)) return false;
    *seconds=e->length_query_succeeded ? (float)e->length_ms/1000.0f : 0.0f;
    return true;
}
/* The six scoped cue settings must be exact. Do not make this a generic
 * audio handler; other SoundEventSettings may consume a shared word.
 * Backend must not apply native Play/OnPlay a second time. */
static inline bool mca_play_event(const McaOps *o,McaEvent *e)
{
    if (!o||!e||e->registered_id<0||!e->name||e->poisoned||
        e->chance!=1.0f||e->cooldown!=0.0f||!isfinite(e->cooldown_timer)) return false;
    if (e->cooldown_timer>0.0f) return true;
    if (e->loop) {
        bool playing,stopping;
        if (!mca_state(o,e->registered_id,0,&playing)) return false;
        if (playing) {
            if (!mca_state(o,e->registered_id,4,&stopping)) return false;
            if (!stopping) { e->touched=true; return true; }
        }
    }
    if (!o->send_25||!o->request_start||!o->observe_playback||
        !e->has_observed_bubble_binding||
        (e->paused_on_start&&!o->set_paused)) return false;
    float duration=0.0f;
    bool bubble=e->bubble_loc&&e->bubble_loc[0];
    if (bubble&&(!o->send_29||!mca_authored_duration(e,&duration))) return false;
    int id=e->registered_id;
    if (e->paused_on_start&&!o->set_paused(o->ctx,id,true)) goto failed;
    if (!o->send_25(o->ctx,e->name)||!o->request_start(o->ctx,id)) goto failed;
    McaPlayback discard;
    if (!o->observe_playback(o->ctx,id,&discard)) goto failed;
    e->cooldown_timer=e->cooldown;
    if (bubble&&!o->send_29(o->ctx,e->resolved_character,e->bubble_loc,e->name,duration))
        goto failed;
    e->touched=true;
    return true;
failed:
    e->poisoned=true; /* no retry after partial dispatch */
    return false;
}
static inline bool mca_play_indexed(const McaOps *o,int index)
{
    McaEvent *e;
    if (index==-1) return true;
    return o&&index>=0&&o->event_for_index&&o->event_for_index(o->ctx,index,&e)&&
           e&&e->registered_id==index&&mca_play_event(o,e);
}
typedef struct { bool started; int index; } McaAction;
/* Scheduler calls at actual authored PlaySFX action; City already owns
 * roster/cue randomness and uses play_indexed only after that selection. */
static inline bool mca_sfx_action_start(McaAction *s,const McaBinding *binding,
    const McaOps *o,bool skipped)
{
    /* Normal scoped flow does not skip this action. Generic skip-mode
     * IsDone still queries SoundID and is outside this adapter. */
    if (!s||!binding||!binding->cue||binding->scope==MCA_CITY||skipped) return false;
    *s=(McaAction){true,-1};
    int id;
    if (!o||!o->resolve_sfx||!o->resolve_sfx(o->ctx,binding->cue,&id)||id< -1) return false;
    s->index=id;
    if (id<0) return true;
    McaEvent *e;
    if (!o->event_for_index||!o->event_for_index(o->ctx,id,&e)||!e||e->registered_id!=id)
        return false;
    return e->loop ? o->register_cutscene_loop&&o->register_cutscene_loop(o->ctx,id)
                   : mca_play_event(o,e);
}
/* Stock callable property only; never poll as a blocker for these actions. */
static inline bool mca_action_done(const McaAction *s,const McaOps *o,bool *out)
{
    if (!s||!out) return false;
    if (!s->started) { *out=false; return true; }
    if (s->index==-1) { *out=true; return true; }
    bool playing;
    if (s->index<0||!mca_state(o,s->index,0,&playing)) return false;
    *out=!playing;
    return true;
}
/* Actual outer AudioManager.Tick. Deliberately no scene sustain parameter. */
static inline bool mca_tick_registered_fmod_event(McaEvent *e,const McaOps *o,
    float outer_dt,bool context_frame_changed)
{
    if (!e||!o||e->registered_id<0||e->poisoned||
        !isfinite(outer_dt)||outer_dt<0.0f||!isfinite(e->cooldown_timer)) return false;
    if (e->cooldown_timer>0.0f) e->cooldown_timer-=outer_dt;
    if (!context_frame_changed) return true;
    if (e->loop&&!e->music&&!e->touched) {
        bool playing,stopping;
        if (!mca_state(o,e->registered_id,0,&playing)) return false;
        if (playing) {
            if (!mca_state(o,e->registered_id,4,&stopping)) return false;
            if (!stopping&&(!o->stop_mode0||!o->stop_mode0(o->ctx,e->registered_id))) {
                e->poisoned=true; return false;
            }
        }
    }
    e->touched=false;
    return true;
}
static inline bool mca_legacy_may_clear_keepalive(bool frame_changed,
    bool context_loading,bool has_context,bool scene_sustain_loops)
{
    bool sustain=!context_loading&&has_context&&scene_sustain_loops;
    return frame_changed&&!sustain;
}
typedef bool (*McaMenuPauseEvents)(void *,bool pause_nonmusic);
typedef bool (*McaMenuPauseParameter)(void *,float raw_hud_pause_value);
static inline bool mca_hud_audio_pause(bool *was_effectively_paused,bool raw_hud_pause,
    bool level_complete,McaMenuPauseEvents events,McaMenuPauseParameter param,void *ctx)
{
    if (!was_effectively_paused) return false;
    bool effective=raw_hud_pause&&!level_complete;
    if (effective==*was_effectively_paused) return true;
    if (!events||!param||!events(ctx,effective)||!param(ctx,raw_hud_pause?1.0f:0.0f))
        return false;
    *was_effectively_paused=effective;
    return true;
}
#endif
