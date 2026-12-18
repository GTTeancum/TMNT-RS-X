#include "next_eat_garbage.h"

#include <math.h>

enum { PLAYFIELD_BIT = 1 };
static const float reaction_wait = 0.73f;
static const float gravity_acceleration = 800.0f, gravity_target = -1800.0f;
static const float jump_apex_speed = 60.0f;

static bool eat_fail(MarvelEatGarbageBug *s)
{
    if (s)
        s->fault = true;
    return false;
}

static bool observe(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e,
                    MarvelEatActorView *out)
{
    if (!s || s->fault || !e || !e->apply || !e->observe ||
        !e->observe(e->actor, out))
        return eat_fail(s);
    return true;
}

static bool emit(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e,
                 MarvelEatEffect effect)
{
    if (s->fault || !e->apply(e->actor, effect))
        return eat_fail(s);
    return !s->fault;
}

static bool flag(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e,
                 MarvelEatEffectKind kind, bool enabled)
{
    return emit(s, e, (MarvelEatEffect){.kind=kind, .enabled=enabled});
}

static bool play(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e,
                 MarvelEatClip clip)
{
    return emit(s, e, (MarvelEatEffect){.kind=MARVEL_EAT_PLAY_CLIP, .clip=clip});
}

static bool movement(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e,
                     MarvelRunVec3 speed, MarvelRunVec3 max_speed,
                     MarvelRunVec3 acceleration)
{
    return emit(s, e, (MarvelEatEffect){
        .kind=MARVEL_EAT_SET_VELOCITY_MAX_ACCEL, .speed=speed,
        .max_speed=max_speed, .acceleration=acceleration
    });
}

static bool gravity_only(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e)
{
    return movement(s, e, (MarvelRunVec3){0},
                   (MarvelRunVec3){.z=gravity_target},
                   (MarvelRunVec3){.z=gravity_acceleration});
}

/* SpawnSequencePlayer.Stop observes the current action, not the previous
 * completed one. Restoring playfield bit is separate from changing body
 * boundary flags, live wave membership or camera collision permission. */
static bool stop_player(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e)
{
    if (s->action == MARVEL_EAT_JUMP &&
        !flag(s, e, MARVEL_EAT_IGNORE_REPLICATED_POSITION, false))
        return false;
    if (!s->playfield_disabled)
        return true;
    if (!flag(s, e, MARVEL_EAT_UPDATE_SPAWN_FLOOR, true) ||
        !flag(s, e, MARVEL_EAT_PLAYFIELD_ENABLED, true))
        return false;
    s->playfield_disabled = false;
    return true;
}

static bool reset_player(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e)
{
    s->previous_timer = 0.0f;
    s->timer = 0.0f;
    if (!stop_player(s, e))
        return false;
    s->action = MARVEL_EAT_BEFORE_FIRST;
    s->pre_spawn = false;
    return true;
}

static bool pre_spawn(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e)
{
    if (s->pre_spawn)
        return eat_fail(s);
    s->pre_spawn = true;
    s->playfield_disabled = true;
    if (!flag(s, e, MARVEL_EAT_PLAYFIELD_ENABLED, false) ||
        !play(s, e, MARVEL_EAT_CLIP_PRE))
        return false;
    /* PlayAnimation has the base immediate IsDone. PlayNextActions reaches
     * the marker without waiting for its 60-frame looping pre animation. */
    s->timer = s->previous_timer = 0.0f;
    s->action = MARVEL_EAT_MARKER;
    return true;
}

void marvel_eat_init(MarvelEatGarbageBug *s)
{
    if (s)
        *s = (MarvelEatGarbageBug){0};
}

bool marvel_eat_camera_wait_enter(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e)
{
    MarvelEatActorView v;
    return observe(s, e, &v) && v.body.authority &&
           flag(s, e, MARVEL_EAT_BODY_ENABLED, false) &&
           reset_player(s, e) && pre_spawn(s, e);
}

bool marvel_eat_camera_wait_exit(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e)
{
    MarvelEatActorView v;
    /* No typed SpawnDisablePhysics in this actor's sequence. */
    return observe(s, e, &v) && flag(s, e, MARVEL_EAT_BODY_ENABLED, true);
}

bool marvel_eat_deliver(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e,
                        MarvelEatSignal signal, MarvelEatDelivery *delivery)
{
    MarvelEatActorView v;
    if (!delivery || !observe(s, e, &v) || !v.body.authority ||
        (signal != MARVEL_EAT_PROP_11 && signal != MARVEL_EAT_CAMERA_36))
        return eat_fail(s);
    if (v.body.dead || v.body.entered_combat) {
        *delivery = MARVEL_EAT_REJECTED_DEAD_OR_COMBAT;
        return true;
    }
    if ((signal == MARVEL_EAT_CAMERA_36 &&
         !flag(s, e, MARVEL_EAT_REMEMBER_CAMERA_SENDER, true)) ||
        !reset_player(s, e) ||
        !flag(s, e, MARVEL_EAT_CHANGE_OUTER_SPAWNING, true) ||
        !flag(s, e, MARVEL_EAT_SET_ACTIVE, true))
        return false;
    *delivery = MARVEL_EAT_ACCEPTED;
    return true;
}

bool marvel_eat_outer_enter(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e)
{
    MarvelEatActorView v;
    if (!observe(s, e, &v))
        return false;
    /* Do NOT check entered_combat here. Same-state ChangeState ran old
     * Spawning.Exit after Reset. The accepted sender already checked the
     * guard, and old Exit can set that latch before this new Enter. */
    if (!s->pre_spawn && !pre_spawn(s, e))
        return false;
    if (s->action != MARVEL_EAT_MARKER)
        return eat_fail(s);
    s->pre_spawn = false;
    if (!flag(s, e, MARVEL_EAT_RECOMPUTE_VISIBILITY, true) ||
        !play(s, e, MARVEL_EAT_CLIP_REACT))
        return false;
    s->timer = s->previous_timer = 0.0f;
    s->action = MARVEL_EAT_WAIT;
    return true;
}

static bool exit_nested(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e)
{
    if (s->nested == MARVEL_EAT_JUMP_FALL) {
        if (!flag(s, e, MARVEL_EAT_CLEAR_FALL_TARGET, true) ||
            !flag(s, e, MARVEL_EAT_CLIENT_HIT_MOVEMENT, true))
            return false;
    } else if (s->nested == MARVEL_EAT_LAND) {
        if (!gravity_only(s, e))
            return false;
    }
    return true;
}

static bool begin_jump(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e,
                       const MarvelEatActorView *v)
{
    if (s->nested != MARVEL_EAT_JUMP_FALL && s->nested != MARVEL_EAT_LAND) {
        /* DegreeToRadian(45) is float multiply, Vector2FromAngle uses double
         * trig then float casts; vertical angle zero gives (cos,sin)=(1,0).
         * InvertFacing flips X only. Horizontal motion keeps its launch target. */
        const float radians = 0.01745329238474369f * 45.0f;
        float x = (float)cos((double)radians), y = (float)sin((double)radians);
        if (fabsf(x) < 1.0e-7f) x = 0.0f;
        if (fabsf(y) < 1.0e-7f) y = 0.0f;
        const MarvelRunVec3 velocity = {
            (v->body.facing_right ? x : -x) * 250.0f, y * 250.0f, 0.0f
        };
        const MarvelRunVec3 max_speed = {velocity.x, velocity.y, gravity_target};
        if (!movement(s, e, velocity, max_speed,
                      (MarvelRunVec3){.z=gravity_acceleration}) ||
            !flag(s, e, MARVEL_EAT_PASSIVE_SPEED, false) ||
            !play(s, e, MARVEL_EAT_CLIP_FALL))
            return false;
        s->nested = MARVEL_EAT_JUMP_FALL;
        s->waiting_for_collision_update = true;
        if (!flag(s, e, MARVEL_EAT_CLIENT_HIT_MOVEMENT, false))
            return false;
    }
    return flag(s, e, MARVEL_EAT_IGNORE_REPLICATED_POSITION, true);
}

static bool exhausted(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e)
{
    MarvelEatActorView v;
    s->action = MARVEL_EAT_ACTIONS_DONE;
    if (!stop_player(s, e) || !observe(s, e, &v))
        return false;
    /* The previously waiting Jump action is already skipped: don't call its
     * Stop merely because it completed. Preserve source ignore flag behavior. */
    return !v.body.authority || v.body.outer_changed ||
           flag(s, e, MARVEL_EAT_REQUEST_PENDING, true);
}

bool marvel_eat_outer_tick(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e,
                           float dt)
{
    MarvelEatActorView v;
    if (!observe(s, e, &v) || !isfinite(dt) || dt < 0.0f)
        return eat_fail(s);
    if (!v.in_outer_spawning)
        return true;
    if (s->action == MARVEL_EAT_ACTIONS_DONE)
        return exhausted(s, e);
    if (s->action != MARVEL_EAT_WAIT && s->action != MARVEL_EAT_JUMP)
        return eat_fail(s);
    s->previous_timer = s->timer;
    s->timer += dt;
    if (!isfinite(s->timer))
        return eat_fail(s);
    if (s->action == MARVEL_EAT_WAIT) {
        if (s->timer < reaction_wait)
            return true;
        s->timer = s->previous_timer = 0.0f;
        s->action = MARVEL_EAT_JUMP;
        return begin_jump(s, e, &v);
    }
    if (s->nested == MARVEL_EAT_JUMP_FALL || s->nested == MARVEL_EAT_LAND)
        return true;
    s->timer = s->previous_timer = 0.0f;
    return exhausted(s, e);
}

static bool land(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e,
                 bool has_clip)
{
    const MarvelRunVec3 zero = {0};
    if (!exit_nested(s, e))
        return false;
    s->nested = MARVEL_EAT_LAND;
    return movement(s, e, zero, zero, zero) &&
           (!has_clip || play(s, e, MARVEL_EAT_CLIP_LAND));
}

bool marvel_eat_nested_tick(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e)
{
    MarvelEatActorView v;
    if (!observe(s, e, &v))
        return false;
    if (s->nested == MARVEL_EAT_LAND) {
        if (v.land_clip_exists && !v.clip_finished)
            return true;
        if (!exit_nested(s, e))
            return false;
        s->nested = MARVEL_EAT_IDLE;
        return gravity_only(s, e) &&
               (v.clip == MARVEL_EAT_CLIP_IDLE || play(s, e, MARVEL_EAT_CLIP_IDLE));
    }
    if (s->nested != MARVEL_EAT_JUMP_FALL || !v.body.displacement_enabled)
        return true;
    if (s->waiting_for_collision_update) {
        s->waiting_for_collision_update = false;
        return true;
    }
    float vz = v.body.speed.z;
    if (!isfinite(vz))
        return eat_fail(s);
    if (v.on_ground && vz <= 0.0f)
        return land(s, e, v.land_clip_exists);
    MarvelEatClip goal = v.clip;
    if (vz > 0.0f)
        goal = vz < jump_apex_speed && v.clip == MARVEL_EAT_CLIP_UP ?
               MARVEL_EAT_CLIP_APEX : MARVEL_EAT_CLIP_UP;
    else if (v.clip == MARVEL_EAT_CLIP_APEX && v.clip_finished)
        goal = MARVEL_EAT_CLIP_FALL;
    return goal == v.clip || play(s, e, goal);
}

bool marvel_eat_outer_post_tick(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e)
{
    MarvelEatActorView v;
    if (!observe(s, e, &v))
        return false;
    if (!s->playfield_disabled || s->action == MARVEL_EAT_BEFORE_FIRST ||
        s->action == MARVEL_EAT_ACTIONS_DONE || !v.body.displacement_enabled)
        return true;
    if (!isfinite(v.body.speed.z))
        return eat_fail(s);
    return v.body.speed.z > 0.0f || flag(s, e, MARVEL_EAT_UPDATE_SPAWN_FLOOR, false);
}

bool marvel_eat_nested_post_tick(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e)
{
    MarvelEatActorView v;
    if (!observe(s, e, &v))
        return false;
    if (s->nested != MARVEL_EAT_JUMP_FALL)
        return true;
    MarvelRunVec3 p = v.body.position;
    if (!isfinite(p.x) || !isfinite(p.y) || !isfinite(p.z) ||
        !isfinite(v.source_fall_target_z))
        return eat_fail(s);
    if (p.z >= v.source_fall_target_z)
        return true;
    /* Stock strict Fallback, distinct from native grounded transition. The
     * target is Enemy's saved field; scene physics is not manufactured here. */
    p.z = v.source_fall_target_z;
    return emit(s, e, (MarvelEatEffect){.kind=MARVEL_EAT_SET_POSITION, .position=p}) &&
           flag(s, e, MARVEL_EAT_RESET_DISPLACEMENT_ALL, true) &&
           land(s, e, v.land_clip_exists);
}

static bool enter_combat(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e)
{
    MarvelEatActorView v;
    if (!observe(s, e, &v))
        return false;
    if (!v.body.active || v.body.entered_combat)
        return true;
    if (!(v.body.collision_mask & PLAYFIELD_BIT) ||
        !flag(s, e, MARVEL_EAT_INITIAL_ATTACK_COOLDOWN, true) ||
        !observe(s, e, &v))
        return eat_fail(s);
    return (!marvel_run_camera_collision_ready(&v.body) ||
            flag(s, e, MARVEL_EAT_ENABLE_CAMERA_COLLISION, true)) &&
           flag(s, e, MARVEL_EAT_COMBAT_TRIGGER, true) &&
           flag(s, e, MARVEL_EAT_MARK_ENTERED_COMBAT, true);
}

static bool clear_nested(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e)
{
    if (!exit_nested(s, e))
        return false;
    s->nested = MARVEL_EAT_NONE;
    return true;
}

bool marvel_eat_outer_exit(MarvelEatGarbageBug *s, const MarvelEatEnvironment *e)
{
    MarvelEatActorView v;
    if (!observe(s, e, &v))
        return false;
    if (s->action == MARVEL_EAT_ACTIONS_DONE) {
        if (!enter_combat(s, e))
            return false;
    } else if (!v.body.entered_combat) {
        /* InterruptSpawnSequence accepts BeforeFirst after sender Reset:
         * IsDone is false with a null index. This is the same-state restart
         * edge of camera-first and garbage-first when second sender is early. */
        if (!stop_player(s, e) || !clear_nested(s, e) || !enter_combat(s, e))
            return false;
    }
    return stop_player(s, e) && clear_nested(s, e);
}

bool marvel_eat_ground_clock(float *t, float dt, bool has_scene_body,
                             bool enabled, bool fall_through, float z, float vz)
{
    if (!t || !isfinite(*t) || !isfinite(dt) || dt < 0.0f ||
        !isfinite(z) || !isfinite(vz))
        return false;
    if (!has_scene_body || !enabled)
        return true;
    if (z < 0.0f && !fall_through && vz <= 0.0f)
        *t = 0.0f;
    else {
        float updated = *t + dt;
        if (!isfinite(updated))
            return false;
        *t = updated;
    }
    return true;
}

bool marvel_eat_is_on_ground(float t, bool has_scene_body, bool enabled, float vz)
{
    const bool going_towards_floor = !has_scene_body || !enabled || vz <= 0.0f;
    return isfinite(t) && isfinite(vz) && t <= 0.03f && going_towards_floor;
}

void marvel_garbage_init(MarvelGarbageProp *p)
{
    if (p)
        *p = (MarvelGarbageProp){0};
}

static bool prop_fail(MarvelGarbageProp *p)
{
    if (p)
        p->fault = true;
    return false;
}

static bool prop_observe(MarvelGarbageProp *p, const MarvelGarbageEnvironment *e,
                         bool *frozen, bool *authority)
{
    if (!p || p->fault || !e || !e->observe || !e->apply ||
        !e->observe(e->prop, frozen, authority))
        return prop_fail(p);
    return true;
}

static bool prop_effect(MarvelGarbageProp *p, const MarvelGarbageEnvironment *e,
                        MarvelGarbageEffectKind kind, bool enabled, float dt)
{
    if (p->fault || !e->apply(e->prop, (MarvelGarbageEffect){kind, dt, enabled}))
        return prop_fail(p);
    return !p->fault;
}

#define PROP(kind, enabled) prop_effect(p, e, MARVEL_GARBAGE_##kind, enabled, 0.0f)

bool marvel_garbage_can_be_hurt(bool ordinary_character_flag, bool visible_on_screen)
{
    return ordinary_character_flag && visible_on_screen;
}

bool marvel_garbage_local_attack_result(MarvelGarbageProp *p,
                                        const MarvelGarbageEnvironment *e,
                                        int result_kind, bool dead)
{
    bool frozen, authority;
    if (!prop_observe(p, e, &frozen, &authority))
        return false;
    if (result_kind == 0 || result_kind == 2) {
        if (dead) {
            /* DamageTaker already admitted the actual hit. Store the current
             * result used by face/instigator before synchronous PreDeath.Enter. */
            if (p->stage != MARVEL_GARBAGE_IDLE)
                return prop_fail(p);
            p->stage = MARVEL_GARBAGE_PREDEATH;
            if (!PROP(STORE_CURRENT_HIT, true) ||
                !PROP(HURT_ENABLED, false) ||
                !PROP(START_NORMAL_HIT, false) ||
                !PROP(FACE_HIT, true) ||
                !PROP(SHARED_PREDEATH_ENTER, true) ||
                !PROP(LATCH_INSTIGATOR, true))
                return false;
            /* Character.StartPreDeath derives the timer only when Body exists;
             * bounded authored Garbage_002 has a body and exact duration 0. */
            p->predeath_timer_present = true;
            p->predeath_timer = 0.0f;
            if (authority && !PROP(SEND_TARGETED_11, true))
                return false;
            p->local_timer = 0.0f;
        } else if (!PROP(START_NORMAL_HIT, true) ||
                   !PROP(FLASH_IF_CONFIGURED, true) ||
                   !PROP(SHAKE_IF_CONFIGURED, true) ||
                   !PROP(STOP_NORMAL_HIT, true))
            return false;
    }
    return PROP(PROCESSED_ATTACK_AUDIO, true);
}

bool marvel_garbage_tick(MarvelGarbageProp *p, const MarvelGarbageEnvironment *e, float dt)
{
    bool frozen, authority;
    if (!prop_observe(p, e, &frozen, &authority) || !isfinite(dt) || dt < 0.0f)
        return prop_fail(p);
    if (p->stage != MARVEL_GARBAGE_PREDEATH)
        return true;
    if (!prop_effect(p, e, MARVEL_GARBAGE_UPDATE_NORMAL_HIT, true, dt) ||
        !prop_observe(p, e, &frozen, &authority))
        return false;
    if (frozen)
        return true;
    p->local_timer += dt;
    if (p->predeath_timer_present) {
        p->predeath_timer -= dt;
        if (p->predeath_timer > 0.0f)
            return true;
    }
    /* No authored PreDeath animation/override. Synchronous Exit then Death
     * Enter. FX and audio are real separate assets; do not keep object alive
     * until FX or sound ends. Death animation empty + DespawnEvent=Death. */
    if (!PROP(STOP_NORMAL_HIT, false) || !PROP(HURT_ENABLED, true))
        return false;
    p->stage = MARVEL_GARBAGE_DEATH;
    if (!PROP(SPAWN_DEATH_BIN_FX, true) ||
        !PROP(HURT_ENABLED, false) ||
        !PROP(DESPAWN, true))
        return false;
    p->local_timer = 0.0f;
    return PROP(DEATH_AUDIO, true) && PROP(DEATH_NOTICE_46, true);
}

#undef PROP
