#include "cooked_stage01_cinematic_bridge.h"

#include <math.h>

static bool cut_fail(MarvelNYCutPlayerBridge *b)
{
    b->failed=true;
    return false;
}

static bool valid(const MarvelNYCutPlayerBridge *b)
{
    if(!b||b->failed||!b->program||!b->program->initialized||
       b->program->failed||!b->program->owner||!b->inner||!b->outer) return false;
    const MarvelNYCutPlayerOps *o=b->outer;
    return o->view&&o->apply_level_start_spawner_lock&&o->set_failsafe&&o->base_reset&&
        o->fade_reset&&o->publish_cut_lock_flag&&o->set_time&&o->disable_active_and_start_active&&
        o->set_force_network_sync&&o->publish_state&&o->set_background_black&&o->base_tick&&
        o->scene_ready&&o->fade_tick;
}

static bool read_player(const MarvelNYCutPlayerBridge *b,MarvelNYCutPlayerView *v)
{
    *v=(MarvelNYCutPlayerView){0};
    return b->outer->view(b->outer->ctx,b->program->owner,v)&&
        (v->phase==MARVEL_NY_CUT_PLAYER_IDLE||v->phase==MARVEL_NY_CUT_PLAYER_PLAYING||
         v->phase==MARVEL_NY_CUT_PLAYER_FINISHED||v->phase==MARVEL_NY_CUT_PLAYER_UNINITIALIZED)&&
        isfinite(v->time)&&isfinite(v->client_failsafe);
}

static bool start_player(MarvelNYCutPlayerBridge *b,MarvelNYCutPlayerView v)
{
    const MarvelNYCutPlayerOps *o=b->outer;
    const MarvelStage01Id actor=b->program->owner;
    if(!o->set_force_network_sync(o->ctx,actor,v.authority&&v.network_host_synched)||
       !o->publish_state(o->ctx,actor,MARVEL_NY_CUT_PLAYER_PLAYING,false)||
       !read_player(b,&v)||v.phase!=MARVEL_NY_CUT_PLAYER_PLAYING) return false;
    if(!v.editor&&!v.step_playing) {
        const bool wait=v.wait_override_present?v.wait_override:b->program->stored_wait;
        if(!marvel_ny_cut_program_begin(b->program,b->inner,wait,v.can_send_lock,
                                        v.active_scene!=0)) return false;
    }
    return o->set_background_black(o->ctx,actor)&&o->set_time(o->ctx,actor,0.f);
}

bool marvel_ny_cut_player_reset(MarvelNYCutPlayerBridge *b)
{
    if(!valid(b)) return false;
    const MarvelNYCutPlayerOps *o=b->outer;
    const MarvelStage01Id actor=b->program->owner;
    MarvelNYCutPlayerView v;
    if(!o->apply_level_start_spawner_lock(o->ctx,actor)||
       !o->set_failsafe(o->ctx,actor,0.f)||!o->base_reset(o->ctx,actor)||
       !o->fade_reset(o->ctx,actor)||!read_player(b,&v)||
       !o->publish_cut_lock_flag(o->ctx,actor,v.can_send_lock)||
       !marvel_ny_cut_program_reset(b->program,b->inner)||
       !o->set_time(o->ctx,actor,0.f)||!read_player(b,&v)) return cut_fail(b);
    if(v.forced_spawn_skips||v.stage_intro_disabled) {
        if(!o->disable_active_and_start_active(o->ctx,actor)||!read_player(b,&v))
            return cut_fail(b);
    }
    if(v.start_on_reset&&(v.authority||v.can_start_without_authority)&&v.start_active) {
        if(!start_player(b,v)) return cut_fail(b);
    } else if(!o->publish_state(o->ctx,actor,MARVEL_NY_CUT_PLAYER_IDLE,true)||
              (!(v.authority||v.can_start_without_authority)&&!o->set_failsafe(o->ctx,actor,5.f)))
        return cut_fail(b);
    b->reset_done=true;
    return true;
}

static bool tick_inner_player(MarvelNYCutPlayerBridge *b,float dt)
{
    const MarvelNYCutPlayerOps *o=b->outer;
    const MarvelStage01Id actor=b->program->owner;
    MarvelNYCutPlayerView v;
    if(!read_player(b,&v)) return false;
    switch(v.phase) {
    case MARVEL_NY_CUT_PLAYER_IDLE:
        if(!v.audio_initialized) return true;
        if(!(v.authority||v.can_start_without_authority)) {
            if(v.client_failsafe<=0.f) return true;
            const float left=v.client_failsafe-dt;
            if(!o->set_failsafe(o->ctx,actor,left)) return false;
            if(left>0.f) return true;
        }
        if(!o->set_time(o->ctx,actor,0.f)||!read_player(b,&v)) return false;
        return start_player(b,v);
    case MARVEL_NY_CUT_PLAYER_PLAYING:
        /* Scene tick advances the one inner iterator. The outer IsDone
         * edge occurs at the next actor tick, BEFORE a second inner tick. */
        if(v.step_playing) return false; /* manual editor path is not linked here */
        if(!b->program->begun||b->program->exhausted) {
            if(!o->publish_state(o->ctx,actor,MARVEL_NY_CUT_PLAYER_FINISHED,false)||
               !read_player(b,&v)||v.phase!=MARVEL_NY_CUT_PLAYER_FINISHED) return false;
            return o->set_force_network_sync(o->ctx,actor,
                v.authority&&v.network_host_synched&&v.host_send_end);
        }
        {
            bool ready=true;
            if(!v.force_paused&&b->program->waiting&&v.active_scene&&v.can_send_lock&&
               !o->scene_ready(o->ctx,v.active_scene,&ready)) return false;
            b->program->can_send_lock=v.can_send_lock; /* source checks the live flag */
            if(!marvel_ny_cut_program_tick(b->program,b->inner,dt,v.force_paused,
                                           v.active_scene!=0,ready)||
               !read_player(b,&v)) return false;
        }
        return o->set_time(o->ctx,actor,v.time+dt);
    case MARVEL_NY_CUT_PLAYER_FINISHED:
    case MARVEL_NY_CUT_PLAYER_UNINITIALIZED: return true;
    }
    return false;
}

bool marvel_ny_cut_player_tick(MarvelNYCutPlayerBridge *b,float dt)
{
    if(!valid(b)||!b->reset_done||!isfinite(dt)||dt<0.f) return false;
    const MarvelNYCutPlayerOps *o=b->outer;
    const MarvelStage01Id actor=b->program->owner;
    if(!o->base_tick(o->ctx,actor,dt)||!tick_inner_player(b,dt)||
       !o->fade_tick(o->ctx,actor,dt)) return cut_fail(b);
    return true;
}

bool marvel_ny_illustration_context_tick(MarvelNYStoryStartup *s,MarvelStage01Id context,
    const MarvelNYIllustrationTickOps *o,MarvelNYCutPlayerBridge *b,float dt)
{
    if(!s||!s->ops||!context||!o||!b||!valid(b)||!b->reset_done||
       !isfinite(dt)||dt<0.f||s->phase!=MARVEL_NY_STORY_PLAY_ILLUSTRATION||
       s->context!=context||!s->ticket||!s->ops->owns_entered_context||
       !o->menu_base_tick||!o->dialog_tick||!o->disconnect_on_start_if_set||
       !o->owns_cutscene_player||!o->hold_to_skip_tick||
       !s->ops->owns_entered_context(s->ops->ctx,MARVEL_NY_STORY_ILLUSTRATION,s->ticket,context)||
       !o->owns_cutscene_player(o->ctx,context,b->program->owner)) return false;
    if(!o->menu_base_tick(o->ctx,context,dt)||!o->dialog_tick(o->ctx,context,dt)||
       !o->disconnect_on_start_if_set(o->ctx,context)||!marvel_ny_cut_player_tick(b,dt)||
       !o->hold_to_skip_tick(o->ctx,context,dt)||
       !marvel_ny_story_illustration_tail(s,context)) return cut_fail(b);
    return true;
}

bool marvel_ny_cinematic_scene_ready(const MarvelNYCutSceneReadyOps *o,
                                    MarvelStage01Id scene,bool *out)
{
    if(!o||!scene||!out||!o->seat_count||!o->seat_at||!o->roster_ready||
       !o->get_player||!o->player_ready) return false;
    bool any=false;
    const size_t count=o->seat_count(o->ctx);
    for(size_t i=0;i<count;++i) {
        MarvelStage01Id seat=0,player=0;
        bool ready=false;
        if(!o->seat_at(o->ctx,i,&seat)||!seat||!o->roster_ready(o->ctx,seat,&ready))
            return false;
        if(!ready) continue;
        any=true;
        if(!o->get_player(o->ctx,scene,seat,&player)||
           (player&&!o->player_ready(o->ctx,player,&ready))) return false;
        if(player&&!ready) { *out=false;return true; }
    }
    *out=any;
    return true;
}

bool marvel_ny_cinematic_spawn_player(void *ctx,MarvelStage01Id seat,
                                        const float xyz[3],bool at_spawn,bool force)
{
    const MarvelNYCutSpawnBridge *b=ctx;
    if(!b||!b->active_scene||!b->get_scene_spawner||!seat||!xyz||!at_spawn||!force||
       !isfinite(xyz[0])||!isfinite(xyz[1])||!isfinite(xyz[2])) return false;
    MarvelStage01Id scene=0;
    if(!b->active_scene(b->ctx,&scene)) return false;
    if(!scene) return true; /* genuine null Scene2d.Active short circuit */
    MarvelNYSpawnOps spawner={0};
    if(!b->get_scene_spawner(b->ctx,scene,&spawner)) return false;
    MarvelStage01Id spawned[2]={0,0}; /* not a new mapping; the native seat registry owns it */
    const MarvelNYPosition p={xyz[0],xyz[1],xyz[2]};
    return marvel_ny_spawn_seat_pair(&spawner,seat,p,at_spawn,force,spawned)
        != MARVEL_NY_SPAWN_INCOMPLETE;
}
