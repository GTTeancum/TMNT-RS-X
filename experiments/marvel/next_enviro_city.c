#include "next_enviro_city.h"

#include <math.h>
#include <string.h>

static const char enviro_path[] = "Cutscenes\\Level01\\Level01_EnviroSSCity";
static const char enviro_character[] = "SilverSurfer";
static const char enviro_cue[] = "VO/Players/SilverSurfer/Enviro/01_TheCity";

static bool fail(MarvelEnviroCity *s)
{
    if (s)
        s->fault = true;
    return false;
}

static bool ready(const MarvelEnviroCity *s, const MarvelEnviroOps *e)
{
    return s && s->initialized && !s->fault && e && e->observe && e->apply &&
           e->resolve_character && e->roster_count && e->roster_at &&
           e->sound_index && e->random_next && e->play_indexed;
}

static bool observe(MarvelEnviroCity *s, const MarvelEnviroOps *e, MarvelEnviroView *out)
{
    if (!ready(s, e) || !e->observe(e->actor, out))
        return fail(s);
    return true;
}

static bool effect(MarvelEnviroCity *s, const MarvelEnviroOps *e, MarvelEnviroEffectKind kind,
                   bool value, float dt)
{
    if (s->fault || !e->apply(e->actor, (MarvelEnviroEffect){kind, s->phase, dt, value}))
        return fail(s);
    return !s->fault;
}

static bool set_phase(MarvelEnviroCity *s, const MarvelEnviroOps *e, MarvelEnviroPhase phase)
{
    s->phase = phase;
    return effect(s, e, MARVEL_ENVIRO_SET_NATIVE_PHASE, true, 0.0f);
}

bool marvel_enviro_city_init(MarvelEnviroCity *s, const MarvelEnviroData *d)
{
    if (!s || !d || !d->data_path || !d->character_id || !d->cue ||
        strcmp(d->data_path, enviro_path) || strcmp(d->character_id, enviro_character) ||
        strcmp(d->cue, enviro_cue) || d->cast_count != 0 || d->action_count != 1 ||
        d->vo_count != 1 || !d->is_voice_list || d->action_has_cast ||
        d->action_blocking || !d->needs_to_be_alive || !d->wait_until_players_ready ||
        !d->block_wave_completion || d->can_send_cutscene_lock || d->camera_takeover ||
        d->fade_out_music_on_start || d->hide_bodies || d->pause_player_ko ||
        d->render_overlay || d->boss_intro || d->start_on_reset ||
        d->can_start_without_authority)
        return fail(s);
    *s = (MarvelEnviroCity){.phase=MARVEL_ENVIRO_IDLE, .cached_sound_index=-1,
                            .selected_sound_index=-1, .initialized=true};
    return true;
}

static void cutscene_stop(MarvelEnviroCity *s)
{
    /* No preview/casts/looped sounds/lock. This does NOT stop a separately
     * requested nonlooping indexed voice or reset IsStarted. */
    s->enumerator_active = false;
    s->wait_until_ready = false;
}

bool marvel_enviro_city_reset(MarvelEnviroCity *s, const MarvelEnviroOps *e)
{
    MarvelEnviroView v;
    if (!observe(s, e, &v) || s->in_tick ||
        !effect(s, e, MARVEL_ENVIRO_BASE_GAMEOBJECT_RESET, true, 0.0f) ||
        !effect(s, e, MARVEL_ENVIRO_FADE_RESET, true, 0.0f))
        return fail(s);
    s->action_started = false;
    cutscene_stop(s);
    s->time = 0.0f;
    if (!observe(s, e, &v))
        return false;
    if (((v.forced_spawn_position_nonzero && v.force_spawn_skips_this) ||
         v.level_start_cutscene_disabled) &&
        (!effect(s, e, MARVEL_ENVIRO_SET_START_ACTIVE, false, 0.0f) ||
         !effect(s, e, MARVEL_ENVIRO_SET_ACTIVE, false, 0.0f)))
        return false;
    /* StartOnReset is false and CanSendCutsceneLock=false. Reset is never a
     * playback request. Cached SoundID and previous selected IDs are separate
     * from CutsceneAction.Reset clearing IsStarted. */
    if (!set_phase(s, e, MARVEL_ENVIRO_IDLE))
        return false;
    s->reset = true;
    return true;
}

bool marvel_enviro_city_message(MarvelEnviroCity *s, const MarvelEnviroOps *e, uint8_t message)
{
    if (!ready(s, e))
        return fail(s);
    return message != 11 || effect(s, e, MARVEL_ENVIRO_SET_ACTIVE, true, 0.0f);
}

static bool selection(MarvelEnviroCity *s, const MarvelEnviroOps *e)
{
    size_t n;
    MarvelEnviroCharacterId wanted;
    s->selected_sound_index = -1;
    if (!e->resolve_character(e->actor, enviro_character, &wanted) ||
        !e->roster_count(e->actor, &n))
        return fail(s);
    bool eligible = false;
    for (size_t i = 0; i < n; ++i) {
        MarvelEnviroRosterEntry r;
        if (!e->roster_at(e->actor, i, &r))
            return fail(s);
        /* Collect all active non-KO real Player.CurrentCharacterInfo values,
         * not PlayerManager's configured roster, avatar text, or standby. */
        if (r.is_player && r.active && !r.ko && r.current_character &&
            r.current_character == wanted)
            eligible = true;
    }
    if (!eligible)
        return true;
    /* The list contains one authored term even if the eligible roster
     * contains the same character twice. Index is cached only when resolved. */
    if (s->cached_sound_index == -1 &&
        (!e->sound_index(e->actor, enviro_cue, &s->cached_sound_index) ||
         s->cached_sound_index < -1))
        return fail(s);
    if (s->cached_sound_index == -1)
        return true;
    int pick;
    if (!e->random_next(e->actor, 0, 1, &pick) || pick != 0)
        return fail(s);
    s->selected_sound_index = s->cached_sound_index;
    return e->play_indexed(e->actor, s->selected_sound_index, -1) ? true : fail(s);
}

static bool start_playing(MarvelEnviroCity *s, const MarvelEnviroOps *e, const MarvelEnviroView *v)
{
    s->time = 0.0f; /* Idle sets before Start */
    if (!effect(s, e, MARVEL_ENVIRO_SET_FORCE_NETWORK_SYNC,
                v->authority && v->network_host_synched, 0.0f) ||
        !set_phase(s, e, MARVEL_ENVIRO_PLAYING))
        return false;

    /* Cutscene.Start installs the authored readiness latch but immediately
     * calls startNextActions. Single no-cast/nonblocking action starts inline
     * at fastForward=false, exhausts MoveNext, and stops the enumerator. */
    s->enumerator_active = true;
    s->wait_until_ready = true;
    s->action_started = true;
    if (!selection(s, e))
        return false;
    cutscene_stop(s);
    s->time = 0.0f;
    return effect(s, e, MARVEL_ENVIRO_SET_BACKGROUND_BLACK, true, 0.0f);
}

bool marvel_enviro_city_tick(MarvelEnviroCity *s, const MarvelEnviroOps *e, float dt)
{
    MarvelEnviroView v;
    if (!ready(s, e) || !s->reset || s->in_tick || !isfinite(dt) || dt < 0.0f)
        return fail(s);
    s->in_tick = true;
    if (!effect(s, e, MARVEL_ENVIRO_BASE_GAMEOBJECT_TICK, true, dt) ||
        !observe(s, e, &v))
        return fail(s);
    switch (s->phase) {
    case MARVEL_ENVIRO_IDLE:
        if (!v.authority)
            return fail(s); /* bounded offline run has authority */
        if (v.audio_initialized && !start_playing(s, e, &v))
            return false;
        break;
    case MARVEL_ENVIRO_PLAYING:
        /* The native IsDone test is before Cutscene.Tick. For this script
         * the enumerator is gone by last Idle.Tick return; there is no
         * Playing action Tick, duration advance, sound check, or extra wait. */
        if (s->enumerator_active || !set_phase(s, e, MARVEL_ENVIRO_FINISHED) ||
            !effect(s, e, MARVEL_ENVIRO_SET_FORCE_NETWORK_SYNC,
                    v.authority && v.network_host_synched && v.host_send_cutscene_end, 0.0f))
            return fail(s);
        break;
    case MARVEL_ENVIRO_FINISHED:
        break;
    default:
        return fail(s);
    }
    if (!effect(s, e, MARVEL_ENVIRO_FADE_TICK, true, dt))
        return false;
    s->in_tick = false;
    return true;
}

bool marvel_enviro_city_controller_finished(const MarvelEnviroCity *s)
{
    return s && s->initialized && s->reset && !s->fault && s->phase == MARVEL_ENVIRO_FINISHED;
}

bool marvel_enviro_city_counts(const MarvelEnviroCity *s, bool active)
{
    /* Source CutscenePlayer.CanBlockCameraWhenInactive is always false; body
     * Enabled, sound enabled/volume, visible, audio-ready and even the
     * Cutscene's internal IsDone are all distinct from finished outer FSM. */
    return s && s->initialized && !s->fault && active && !marvel_enviro_city_controller_finished(s);
}

bool marvel_enviro_city_action_done(const MarvelEnviroCity *s, const MarvelEnviroOps *e, bool *out)
{
    if (!ready(s, e) || !out)
        return false;
    if (!s->action_started) {
        *out = false;
        return true;
    }
    if (s->selected_sound_index < 0) {
        *out = true;
        return true;
    }
    bool playing;
    if (!e->is_sound_playing || !e->is_sound_playing(e->actor, s->selected_sound_index, &playing))
        return false;
    *out = !playing;
    return true;
}
