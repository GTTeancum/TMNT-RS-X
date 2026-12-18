#include "stage01_arrival.h"
#include <float.h>

static bool observed(const MarvelNYArrivalOps *o, MarvelStage01Id actor, MarvelNYArrivalView *v)
{
    *v = (MarvelNYArrivalView){0};
    return o && actor && o->view && o->effect && o->view(o->world, actor, v) &&
           !v->has_attached_spawner;
}

static bool effect(const MarvelNYArrivalOps *o, MarvelStage01Id actor, MarvelNYArrivalEffect e)
{
    return o->effect(o->world, actor, e, 0);
}

bool marvel_ny_bug_trigger36(const MarvelNYArrivalOps *o, MarvelStage01Id actor,
                             MarvelStage01Id sender)
{
    MarvelNYArrivalView v;
    if (!sender || !observed(o, actor, &v) || !v.authority)
        return false;
    if (v.dead || v.entered_combat)
        return true;
    if (!o->effect(o->world, actor, MARVEL_NY_RECORD_CAMERA_SENDER, sender) ||
        (v.sequence_exists && !effect(o, actor, MARVEL_NY_SEQUENCE_RESET)) ||
        !effect(o, actor, MARVEL_NY_CHANGE_OUTER_SPAWNING) ||
        !effect(o, actor, MARVEL_NY_AWAKE_ACTOR))
        return false;
    /* Observe after synchronous FSM entry, which itself can set this flag. */
    return observed(o, actor, &v) &&
           (!v.ignore_spawn_physics || effect(o, actor, MARVEL_NY_DISABLE_BODY));
}

bool marvel_ny_bug_wait_enter(const MarvelNYArrivalOps *o, MarvelStage01Id actor)
{
    MarvelNYArrivalView v;
    return observed(o, actor, &v) && effect(o, actor, MARVEL_NY_DISABLE_BODY) &&
           (!v.sequence_exists || (effect(o, actor, MARVEL_NY_SEQUENCE_RESET) &&
                                   effect(o, actor, MARVEL_NY_SEQUENCE_PREPARE)));
}

bool marvel_ny_bug_wait_exit(const MarvelNYArrivalOps *o, MarvelStage01Id actor)
{
    MarvelNYArrivalView v;
    return observed(o, actor, &v) &&
           (v.ignore_spawn_physics || effect(o, actor, MARVEL_NY_ENABLE_BODY));
}

bool marvel_ny_bug_spawning_enter(const MarvelNYArrivalOps *o, MarvelStage01Id actor)
{
    MarvelNYArrivalView v;
    return observed(o, actor, &v) &&
           (!v.sequence_exists ||
             ((v.in_pre_spawn || effect(o, actor, MARVEL_NY_SEQUENCE_PREPARE)) &&
              effect(o, actor, MARVEL_NY_SEQUENCE_START_POST)));
}

bool marvel_ny_bug_spawning_tick(const MarvelNYArrivalOps *o, MarvelStage01Id actor, float dt)
{
    MarvelNYArrivalView v;
    if (!observed(o, actor, &v))
        return false;
    if (!v.sequence_exists)
        return effect(o, actor, MARVEL_NY_CHANGE_OUTER_IDLE);
    if (!o->sequence_tick || !o->sequence_tick(o->world, actor, dt) ||
        !observed(o, actor, &v))
        return false;
    return !v.authority || !v.sequence_done || v.outer_state_changed ||
           effect(o, actor, MARVEL_NY_CHANGE_OUTER_IDLE);
}

bool marvel_ny_bug_spawning_exit(const MarvelNYArrivalOps *o, MarvelStage01Id actor)
{
    MarvelNYArrivalView v;
    if (!observed(o, actor, &v))
        return false;
    const MarvelNYArrivalEffect before_stop = v.sequence_exists && !v.sequence_done
                                              ? MARVEL_NY_SEQUENCE_INTERRUPT
                                              : MARVEL_NY_ENTER_COMBAT;
    return effect(o, actor, before_stop) &&
           (!v.sequence_exists || effect(o, actor, MARVEL_NY_SEQUENCE_STOP)) &&
           effect(o, actor, MARVEL_NY_SEQUENCE_NESTED_IDLE);
}

static bool eligible(MarvelNYCombatCandidate a)
{
    return a.actor && a.native_active_player_object && !a.dead && !a.ko_state && !a.ring_full;
}

static bool excluded_seat(const MarvelNYCombatCandidate *a, size_t n, uint64_t seat)
{
    for (size_t i = 0; i < n; ++i) {
        if (eligible(a[i]) && !a[i].grabbed && a[i].player_id == seat)
            return true;
    }
    return false;
}

static MarvelStage01Id nearest(const MarvelNYCombatCandidate *a, size_t n,
                               float x, float y, bool exclude_non_grabbed_seats)
{
    MarvelStage01Id id = 0;
    float best = FLT_MAX;
    for (size_t i = 0; i < n; ++i) {
        if (!eligible(a[i]) ||
            (exclude_non_grabbed_seats && excluded_seat(a, n, a[i].player_id)))
            continue;
        const float dx = a[i].x - x, dy = a[i].y - y;
        const float d2 = dx * dx + dy * dy;
        if (d2 < best) {
            best = d2;
            id = a[i].actor;
        }
    }
    return id;
}

MarvelStage01Id marvel_ny_bug_pick_target(const MarvelNYCombatCandidate *a,
                                         size_t n, float x, float y, bool cheat)
{
    size_t grabbed = 0;
    MarvelStage01Id candidate = 0;
    if ((!a && n) || cheat)
        return 0;
    for (size_t i = 0; i < n; ++i) {
        if (eligible(a[i]) && a[i].grabbed) {
            candidate = a[i].actor;
            ++grabbed;
        }
    }
    if (grabbed == 1)
        return candidate;
    if (grabbed > 1) {
        candidate = nearest(a, n, x, y, true);
        if (candidate)
            return candidate;
    }
    return nearest(a, n, x, y, false);
}

bool marvel_ny_player_light_buffer_clock(float *buffers, size_t n, float *hold, bool *force,
        MarvelNYLightInputView v, float dt, float duration)
{
    if (!buffers || !n || !hold || !force)
        return false;
    if (v.cutscene_owner) {
        for (size_t i = 0; i < n; ++i)
            buffers[i] = 0.0f;
        return true;
    }
    if (!v.freeze_window) {
        for (size_t i = 0; i < n; ++i)
            buffers[i] -= dt;
    }
    if (!v.controller_present)
        return true;
    const bool just = !v.main_hud_paused && v.attack_just_triggered;
    const bool held = !v.main_hud_paused && v.active_player_object && v.attack_triggered;
    if (just) {
        buffers[0] = duration;
        *hold += dt;
        *force = false;
    } else if (held && !*force) {
        *hold += dt;
    } else if (*hold > 0.0f) {
        *hold = 0.0f;
    }
    if (!held)
        *force = false;
    return true;
}

MarvelNYLightOutcome marvel_ny_player_light_request(const MarvelNYLightOps *o,
        MarvelStage01Id actor, float *light, float swap_buffer,
        bool authority, bool ko, bool room_exit, bool control, bool drop, int step)
{
    MarvelStage01Id a = 0;
    bool accepted = false;
    if (!o || !actor || !light || !o->resolve_standard_attack || !o->try_consume_energy ||
        !o->reset_combo_step || !o->enter_state_11)
        return MARVEL_NY_LIGHT_ADAPTER_ERROR;
    if (!authority || ko || room_exit || !control || swap_buffer > 0.0f || !(*light > 0.0f))
        return MARVEL_NY_LIGHT_DEFER_OTHER_BRANCHES;
    *light = 0.0f; /* ShouldAttack consumes before querying actual reserve. */
    if (!o->resolve_standard_attack(o->world, actor, step, &a))
        return MARVEL_NY_LIGHT_ADAPTER_ERROR;
    if (!a || drop)
        return MARVEL_NY_LIGHT_MOVE_AFTER_REJECT;
    if (!o->try_consume_energy(o->world, actor, a, &accepted))
        return MARVEL_NY_LIGHT_ADAPTER_ERROR;
    if (!accepted)
        return MARVEL_NY_LIGHT_MOVE_AFTER_REJECT;
    return o->reset_combo_step(o->world, actor) && o->enter_state_11(o->world, actor)
         ? MARVEL_NY_LIGHT_ENTERED_ATTACK : MARVEL_NY_LIGHT_ADAPTER_ERROR;
}
