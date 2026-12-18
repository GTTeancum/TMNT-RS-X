#ifndef MARVEL_COOKED_CUTSCENE_ACTIONS_LIVE_H
#define MARVEL_COOKED_CUTSCENE_ACTIONS_LIVE_H
#include "cooked_stage01_actions.h"
#include "stage01_boot.h"

typedef struct MarvelNYCutCast {
    MarvelCookedCutsceneCast authored;
    MarvelStage01Id instance;
} MarvelNYCutCast;
typedef struct MarvelNYCutChapter {
    size_t first,count;
    MarvelCookedBytes name;
} MarvelNYCutChapter;
typedef struct MarvelNYCutAction {
    MarvelCookedCutsceneAction authored;
    MarvelStage01Id caster,path;
    bool started,loop_sound;
    float timer,start[3],target[3];
    uint8_t start_rgba[4];
    int32_t animation_loops,sound_index;
} MarvelNYCutAction;
typedef struct MarvelNYCutProgram {
    MarvelNYCutCast *casts;
    MarvelNYCutChapter *chapters;
    MarvelNYCutAction *actions;
    size_t cast_count,chapter_count,action_count,cursor;
    MarvelStage01Id owner; /* native CutscenePlayer that owns these concrete actions */
    bool stored_wait,waiting,can_send_lock,prepared,initialized,begun,exhausted,failed;
} MarvelNYCutProgram;
typedef struct MarvelNYCutBuffers {
    MarvelNYCutCast *casts;
    MarvelNYCutChapter *chapters;
    MarvelNYCutAction *actions;
    size_t casts_size,chapters_size,actions_size; /* capacities in records */
} MarvelNYCutBuffers;
typedef struct MarvelNYCutView {
    MarvelStage01Id actor,animator;
    bool active,animation_finished,can_do,animated_actor_class;
    float position[3],alpha;
    uint8_t anim_rgba[4];
} MarvelNYCutView;
typedef struct MarvelNYCutCurve {
    float position[3],end_offset,evaluated_y;
    bool path_in_z;
} MarvelNYCutCurve;

typedef struct MarvelNYCutOps {
    void *ctx;
    /* Real native Cast construction/Init and virtual Reset; use scene-name
     * binding for GameObjectCast, slot lookup for PlayerCast, animator Asset
     * binding for AnimationCast. No fabricated cast or actor handle. */
    bool (*init_cast)(void *,MarvelStage01Id,const MarvelCookedCutsceneCast *,MarvelStage01Id *);
    bool (*reset_prefix)(void *,MarvelStage01Id); /* source RenderOffset reset, optional preview reset */
    bool (*reset_cast)(void *,MarvelStage01Id,const MarvelCookedCutsceneCast *);
    bool (*clear_reset_lock_owner)(void *,MarvelStage01Id); /* after Stop(false) */
    bool (*get_cast)(void *,MarvelStage01Id,MarvelNYCutView *);
    bool (*cast_tick)(void *,MarvelStage01Id,float);
    bool (*cast_post)(void *,MarvelStage01Id);
    bool (*set_position)(void *,MarvelStage01Id,const float [3]);
    bool (*set_visible)(void *,MarvelStage01Id,bool);
    bool (*set_active)(void *,MarvelStage01Id actor,bool);
    bool (*set_alpha)(void *,MarvelStage01Id,float);
    bool (*set_anim_rgba)(void *,MarvelStage01Id animator,const uint8_t [4]);

    /* Runs real PlayerCast.FindPlayerInfo and ResolvePlayer. These may return
     * zeros for absent seats/actors: that is not a fabricated actor. */
    bool (*resolve_player)(void *,MarvelStage01Id cast,uint8_t player_id,MarvelStage01Id *seat,MarvelStage01Id *actor);
    bool (*spawn_player)(void *,MarvelStage01Id seat,const float [3],bool at_spawn,bool force);
    bool (*spawn_players)(void *,const float [3],bool at_spawn,bool force);

    /* True invocation may represent a legal unresolved null path. Wrong
     * existing concrete cast/asset type fails; no curve approximation. */
    bool (*get_curve)(void *,MarvelStage01Id cast,MarvelStage01Id *);
    bool (*sample_curve)(void *,MarvelStage01Id curve,float ratio,MarvelNYCutCurve *);
    bool (*resolve_animation)(void *,MarvelStage01Id animator,MarvelCookedBytes typed_id,
                              MarvelCookedBytes fallback_name,int32_t *chosen,int32_t *current);
    bool (*actor_play_animation)(void *,MarvelStage01Id actor,MarvelCookedBytes fallback_name);
    bool (*animator_replay)(void *,MarvelStage01Id animator); /* real Replay(false) */
    bool (*animator_select)(void *,MarvelStage01Id animator,int32_t animation);

    /* Typed dispatch only; no replacement audio clock and no output in this
     * module. sound_info is the native index/looping query on SoundID. */
    bool (*sound_info)(void *,MarvelCookedBytes,bool *looped,int32_t *index);
    bool (*sound_request)(void *,MarvelCookedBytes);
    bool (*loop_sound_request)(void *,int32_t index);
    bool (*sound_playing)(void *,MarvelCookedBytes,bool *);
    bool (*music_request)(void *,MarvelCookedBytes,bool loop); /* original 0 1.0 args */
    bool (*music_playing)(void *,bool *);
    bool (*screen_fade)(void *,MarvelStage01Id owner,bool start,float duration,const uint8_t [4]);
    bool (*screen_is_fading)(void *,MarvelStage01Id owner,bool *);
    /* Native Start after resolving PlayerCast and before initial actions:
     * fade-out-music option and native spawner/#15/#30 lock effects. */
    bool (*start_effects_after_resolve)(void *,MarvelStage01Id);
    /* Real Cutscene.Stop; external lock/message effects are owned there. */
    bool (*stop)(void *,MarvelStage01Id,bool send_unlock);
} MarvelNYCutOps;

/* Decode source metadata into original typed program and stage storage. No
 * content is launched and unsupported variants fail. Caller owns slices. */
bool marvel_ny_cut_program_read(MarvelCookedBytes,const MarvelNYCutBuffers *,MarvelNYCutProgram *,
                                 MarvelCookedActionIssue *);
bool marvel_ny_cut_program_init(MarvelNYCutProgram *,const MarvelNYCutOps *,MarvelStage01Id owner);
bool marvel_ny_cut_program_reset(MarvelNYCutProgram *,const MarvelNYCutOps *);
bool marvel_ny_cut_program_stop(MarvelNYCutProgram *,const MarvelNYCutOps *,bool send_unlock);

/* Driver replaces only the inner Cutscene's Start iterator and Tick. Its
 * caller retains real outer CutscenePlayer FSM and FadeFX tick and context transition. Do not subscribe it alongside an
 * existing action-iteration loop on the same actor. */
bool marvel_ny_cut_program_begin(MarvelNYCutProgram *,const MarvelNYCutOps *,bool wait_required,
                                 bool can_send_lock,bool scene_present);
bool marvel_ny_cut_program_tick(MarvelNYCutProgram *,const MarvelNYCutOps *,float dt,
                                bool force_paused,bool scene_present,bool scene_ready_for_lock);

/* These are also exposed for existing typed action schedulers to call in
 * their authoritative order, INSTEAD of invoking program_begin/tick. */
bool marvel_ny_cut_action_start(MarvelNYCutProgram *,const MarvelNYCutOps *,size_t index,bool scene_present);
bool marvel_ny_cut_action_done(const MarvelNYCutProgram *,const MarvelNYCutOps *,size_t index,bool *done);
bool marvel_ny_cut_action_tick(MarvelNYCutProgram *,const MarvelNYCutOps *,size_t index,float dt);
bool marvel_ny_cut_play_looping_sounds(const MarvelNYCutProgram *,const MarvelNYCutOps *);

/* Optional actual portable FadeFX backing state. Invoke on the owning
 * CutscenePlayer clock after action scheduling, not inside action Tick. */
typedef struct MarvelNYCutFadeFX {
    float duration,timer,forced_intensity;
    uint8_t rgba[4],state;
    bool state_changed,force_intensity;
} MarvelNYCutFadeFX;
void marvel_ny_cut_fade_reset(MarvelNYCutFadeFX *);
bool marvel_ny_cut_fade_request(MarvelNYCutFadeFX *,bool start,float duration,const uint8_t [4]);
bool marvel_ny_cut_fade_tick(MarvelNYCutFadeFX *,float);
bool marvel_ny_cut_fade_is_fading(const MarvelNYCutFadeFX *);
float marvel_ny_cut_fade_intensity(const MarvelNYCutFadeFX *);

typedef struct MarvelNYCutCurveKey {
    int32_t continuity;
    float position,tangent_in,tangent_out,value;
} MarvelNYCutCurveKey;
/* Source FNA in-range Hermite/Step and Constant boundary. Expects real keys
 * in native collection order. Nonconstant out-of-range variants fail. */
bool marvel_ny_cut_evaluate_curve(const MarvelNYCutCurveKey *,size_t,int32_t pre_loop,
                                  int32_t post_loop,float input,float *value);
#endif
