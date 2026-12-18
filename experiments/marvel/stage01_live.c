#include "stage01_live.h"

enum { INTRO_IDLE, INTRO_PLAYING, INTRO_FINISHED };

bool marvel_stage01_camera_tick(const MarvelStage01CameraOps *o, MarvelStage01Id camera, float dt)
{
    MarvelStage01CamView v = {0};
    if (!o || !camera || !o->base_tick || !o->view || !o->try_trigger_block ||
        !o->remove_queue_head || !o->clear_owned_block ||
        !o->base_tick(o->world, camera, dt) || !o->view(o->world, camera, &v))
        return false;
    if (v.authority && v.owner)
        return !v.owner_done || o->clear_owned_block(o->world, camera, v.owner);
    if (!v.queue_head || v.cheat_blocks || v.takeover)
        return true;
    if (!(v.head_ratio < v.path_ratio || v.head_trigger_point == 2))
        return true;
    return o->try_trigger_block(o->world, v.queue_head) &&
           o->remove_queue_head(o->world, camera, v.queue_head);
}

bool marvel_stage01_camera_message(const MarvelStage01CameraOps *o, MarvelStage01Id camera,
                                   MarvelStage01Id sender, uint8_t message)
{
    MarvelStage01CamView v = {0};
    if (!o || !camera || !o->view || !o->set_cutscene_sender ||
        !o->reproject_after_takeover || !o->clear_cutscene_sender)
        return false;
    if (message == MARVEL_NY_CUTSCENE_LOCK || message == MARVEL_NY_BOSS_CUTSCENE_LOCK)
        return o->set_cutscene_sender(o->world, camera, sender);
    if (message != MARVEL_NY_CUTSCENE_UNLOCK)
        return true; /* remote #69/#70 excluded from the local seam */
    return o->view(o->world, camera, &v) &&
           (!v.takeover || o->reproject_after_takeover(o->world, camera)) &&
           o->clear_cutscene_sender(o->world, camera);
}


bool marvel_stage01_camera_position(const MarvelStage01CameraOps *o, MarvelStage01Id camera, float dt)
{
    MarvelStage01CamView v = {0};
    if (!o || !camera || !o->view || !o->clear_force_reset || !o->base_update_position ||
        !o->view(o->world, camera, &v))
        return false;
    return v.takeover ? o->clear_force_reset(o->world, camera)
                      : o->base_update_position(o->world, camera, dt);
}

bool marvel_stage01_block_activating_tick(const MarvelStage01ActivationOps *o,
                                          MarvelStage01Id block, float dt)
{
    MarvelStage01ActivationView v = {0};
    bool selected = false;
    if (!o || !block || !o->view || !o->set_timer || !o->wave_content_empty ||
        !o->set_wave_cursor || !o->start_wave || !o->change_active_or_done ||
        !o->view(o->world, block, &v))
        return false;
    if (!v.authority)
        return true;
    if (v.managed_manually)
        return o->change_active_or_done(o->world, block, true);
    if (!v.current_camera)
        return true;
    /* Positive at the start is a whole separate tick, even if subtraction
     * crosses zero. For Intro the authored DelayStart is exactly zero. */
    if (v.left_before_start > 0.0f)
        return o->set_timer(o->world, block, v.left_before_start - dt);
    if (!(v.auto_scroll || v.ignore_waypoints || v.center_in_activation_rectangle ||
          v.path_ratio_equals_midpoint))
        return true;
    return o->wave_content_empty(o->world, block) &&
           o->set_wave_cursor(o->world, block, -1) &&
           o->start_wave(o->world, block, &selected) &&
           o->change_active_or_done(o->world, block, selected);
}

bool marvel_stage01_scene_ready_for_lock(const MarvelStage01Seat *seats, size_t count)
{
    bool any_ready = false;
    size_t i;
    if (!seats && count)
        return false;
    for (i = 0; i < count; ++i) {
        if (!seats[i].roster_ready)
            continue;
        any_ready = true;
        if (seats[i].mapped_player && !seats[i].mapped_player_ready)
            return false;
    }
    return any_ready;
}

bool marvel_stage01_player_unlock_tick(bool has_current_cutscene, float dt, float *native_timer)
{
    if (!native_timer)
        return false;
    if (has_current_cutscene) {
        *native_timer = 0.10000000149011612f;
        return false;
    }
    *native_timer -= dt;
    return *native_timer <= 0.0f;
}

bool marvel_stage01_intro_init(MarvelStage01Intro *s, MarvelStage01Id intro)
{
    if (!s || !intro)
        return false;
    *s = (MarvelStage01Intro){0};
    s->actor = intro;
    return true;
}

static bool read_action(const MarvelStage01IntroOps *o, MarvelStage01Intro *s,
                        size_t index, MarvelStage01ActionView *a)
{
    *a = (MarvelStage01ActionView){0};
    return index < s->count && o->action(o->world, s->actor, index, a) && a->id;
}

static bool start_next_actions(const MarvelStage01IntroOps *o, MarvelStage01Intro *s)
{
    while (s->cursor < s->count) {
        MarvelStage01ActionView a;
        const size_t start = s->cursor++;
        if (!read_action(o, s, start, &a) || !o->action_start(o->world, s->actor, a.id) ||
            !read_action(o, s, start, &a))
            return false;
        if (a.blocking)
            return true;
    }
    if (!o->stop_effect(o->world, s->actor))
        return false;
    s->wait_until_ready = false;
    s->exhausted = true;
    return true;
}

static bool tick_cinematic_actions(const MarvelStage01IntroOps *o, MarvelStage01Intro *s,
                                  MarvelStage01IntroView v, float dt)
{
    MarvelStage01ActionView a;
    size_t i;
    if (v.force_paused)
        return true;
    if (s->wait_until_ready) {
        if (v.scene_present && s->send_cutscene_lock && !v.scene_ready_for_lock)
            return true;
        s->wait_until_ready = false;
    }
    if (!o->cast_tick(o->world, s->actor, dt))
        return false;
    for (i = 0; i < s->count; ++i) {
        if (!read_action(o, s, i, &a))
            return false;
        if (a.started && !o->action_tick(o->world, s->actor, a.id, dt))
            return false;
    }
    if (!o->cast_post(o->world, s->actor) || !o->looping_sounds(o->world, s->actor))
        return false;
    if (s->cursor == 0 || !read_action(o, s, s->cursor - 1, &a))
        return false;
    return !a.done || start_next_actions(o, s);
}

bool marvel_stage01_intro_tick(const MarvelStage01IntroOps *o, MarvelStage01Intro *s, float dt)
{
    MarvelStage01IntroView v = {0};
    if (!o || !s || !s->actor || !o->base_tick || !o->fade_tick || !o->view ||
        !o->start_prefix || !o->action_count || !o->action || !o->action_start ||
        !o->action_tick || !o->cast_tick || !o->cast_post || !o->looping_sounds ||
        !o->stop_effect || !o->enter_finished || !o->base_tick(o->world, s->actor, dt) ||
        !o->view(o->world, s->actor, &v))
        return false;
    switch (s->phase) {
    case INTRO_IDLE:
        if (!v.authority && !v.can_start_without_authority)
            return false; /* actual local Story only, not the remote 5s fail-safe */
        if (v.audio_initialized) {
            s->phase = INTRO_PLAYING;
            s->time = 0.0f;
            if (!o->start_prefix(o->world, s->actor, &s->wait_until_ready, &s->send_cutscene_lock))
                return false;
            s->count = o->action_count(o->world, s->actor);
            if (!s->count || !start_next_actions(o, s))
                return false;
        }
        break;
    case INTRO_PLAYING:
        if (s->exhausted) {
            s->phase = INTRO_FINISHED;
            if (!o->enter_finished(o->world, s->actor))
                return false;
        } else {
            if (!tick_cinematic_actions(o, s, v, dt))
                return false;
            s->time += dt;
        }
        break;
    case INTRO_FINISHED:
        break;
    default:
        return false;
    }
    return o->fade_tick(o->world, s->actor, dt);
}
