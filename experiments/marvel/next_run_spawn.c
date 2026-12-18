#include "next_run_spawn.h"

#include <float.h>
#include <limits.h>
#include <math.h>

enum { PLAYFIELD_BIT = 1, CAMERA_BIT = 1024 };

static bool finite_vec(MarvelRunVec3 v)
{
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

static bool fail(MarvelRunSpawn *s)
{
    if (s)
        s->fault = true;
    return false;
}

static bool observe(MarvelRunSpawn *s, const MarvelRunEnvironment *e,
                    MarvelRunActorView *v)
{
    if (!s || s->fault || !e || !e->observe || !e->apply || !e->observe(e->actor, v))
        return fail(s);
    return true;
}

static bool emit(MarvelRunSpawn *s, const MarvelRunEnvironment *e,
                 MarvelRunEffectKind kind, MarvelRunVec3 value, bool enabled)
{
    if (s->fault || !e->apply(e->actor, (MarvelRunEffect){kind, value, enabled}))
        return fail(s);
    return !s->fault; /* apply may call the outer Exit hook synchronously */
}

static bool flag(MarvelRunSpawn *s, const MarvelRunEnvironment *e,
                 MarvelRunEffectKind kind, bool v)
{
    return emit(s, e, kind, (MarvelRunVec3){0}, v);
}

bool marvel_run_spawn_init(MarvelRunSpawn *s, MarvelRunSpawnConfig c)
{
    if (!s || (c.route != MARVEL_RUN_80_NO_WAIT &&
               c.route != MARVEL_RUN_100_NO_WAIT &&
               c.route != MARVEL_RUN_140_ATTACK) ||
        !isfinite(c.run_speed) || c.run_speed <= 0.0f ||
        !isfinite(c.run_acceleration) || c.run_acceleration <= 0.0f ||
        !isfinite(c.gravity_acceleration) || c.gravity_acceleration <= 0.0f ||
        !isfinite(c.gravity_max_speed) || c.gravity_max_speed >= 0.0f)
        return fail(s);
    *s = (MarvelRunSpawn){.config=c, .stage=MARVEL_RUN_FRESH,
                         .last_dist_sq=FLT_MAX};
    return true;
}

bool marvel_run_spawn_prepare(MarvelRunSpawn *s, const MarvelRunEnvironment *e)
{
    MarvelRunActorView v;
    if (!observe(s, e, &v) || !v.authority || s->stage != MARVEL_RUN_FRESH)
        return fail(s);
    s->stage = MARVEL_RUN_WAIT_TRIGGER; /* first action is SpawnTrigger */
    s->playfield_disabled = true;
    return flag(s, e, MARVEL_RUN_DISABLE_PLAYFIELD, true);
}

static bool reset_displacement(MarvelRunSpawn *s, const MarvelRunEnvironment *e)
{
    return emit(s, e, MARVEL_RUN_RESET_DISPLACEMENT,
            (MarvelRunVec3){s->config.gravity_acceleration, 0.0f,
                             s->config.gravity_max_speed}, true);
}

bool marvel_run_spawn_start_post(MarvelRunSpawn *s, const MarvelRunEnvironment *e)
{
    MarvelRunActorView v;
    if (!observe(s, e, &v) || !v.authority || v.dead || v.entered_combat ||
        s->stage != MARVEL_RUN_FRESH)
        return fail(s);
    if (!marvel_run_spawn_prepare(s, e))
        return false;
    if (!flag(s, e, MARVEL_RUN_RECOMPUTE_VISIBILITY, true) ||
        !observe(s, e, &v) ||
        !v.camera_resolved || v.screen_left >= v.screen_right ||
        !finite_vec(v.position))
        return fail(s);

    int32_t left, right;
    switch (v.frame) {
    case MARVEL_RUN_FRAME_VALID:
        left = v.frame_left;
        right = v.frame_right;
        if (right < left)
            return fail(s);
        break;
    case MARVEL_RUN_FRAME_SOURCE_INVALID:
        left = 0;
        right = 20;
        break;
    default:
        return fail(s);
    }

    const int64_t new_x = v.facing_right ?
            (int64_t)v.screen_left - right : (int64_t)v.screen_right - left;
    if (new_x < INT32_MIN || new_x > INT32_MAX)
        return fail(s);
    MarvelRunVec3 new_position = v.position;
    new_position.x = (float)new_x;

    /* Sample frame before selecting the locomotion clip. In nested RunIn
     * Enter, actual movement resets before the later SetSeekDestination. */
    s->stage = MARVEL_RUN_TRAVERSING;
    if (!emit(s, e, MARVEL_RUN_SET_POSITION, new_position, true) ||
        !flag(s, e, MARVEL_RUN_START_RUNNING, true) ||
        !flag(s, e, MARVEL_RUN_ENABLE_BODY, true) ||
        !reset_displacement(s, e) ||
        !flag(s, e, MARVEL_RUN_BOUNDARY_X, false) ||
        !flag(s, e, MARVEL_RUN_PASSIVE_SPEED, false) ||
        !flag(s, e, MARVEL_RUN_CLEAR_TARGET, true) ||
        !observe(s, e, &v))
        return false;
    /* Source obtains the current camera a second time after nested Enter. */
    if (!v.camera_resolved || v.screen_left >= v.screen_right || !finite_vec(v.position))
        return fail(s);
    s->seek_x = v.facing_right ? (float)v.screen_left + (float)s->config.route
                              : (float)v.screen_right - (float)s->config.route;
    s->seek_y = v.position.y;
    s->last_dist_sq = FLT_MAX;
    s->seek_present = true;
    return emit(s, e, MARVEL_RUN_SET_SEEK,
                (MarvelRunVec3){s->seek_x, s->seek_y, 0.0f}, true);
}

static int sign(float x)
{
    return (x > 0.0f) - (x < 0.0f);
}

static bool leave_nested_run(MarvelRunSpawn *s, const MarvelRunEnvironment *e)
{
    MarvelRunActorView v;
    return observe(s, e, &v) &&
           flag(s, e, MARVEL_RUN_BOUNDARY_X, true) &&
           flag(s, e, MARVEL_RUN_PASSIVE_SPEED, v.passive_speed_allowed);
}

bool marvel_run_spawn_nested_tick(MarvelRunSpawn *s, const MarvelRunEnvironment *e)
{
    if (!s || s->fault)
        return false;
    if (s->outer_exit_seen || s->stage != MARVEL_RUN_TRAVERSING)
        return true;

    MarvelRunActorView v;
    if (!observe(s, e, &v) ||
        !flag(s, e, MARVEL_RUN_UPDATE_RUNNING, true) ||
        !observe(s, e, &v))
        return false;
    if (!s->seek_present)
        return true; /* source UpdateRunning still executes */
    if (!finite_vec(v.position) || !finite_vec(v.speed) ||
        !finite_vec(v.max_speed) || !isfinite(v.movement_speed_factor))
        return fail(s);

    float dx = s->seek_x - v.position.x;
    float dy = s->seek_y - v.position.y;
    float dist_sq = dx*dx + dy*dy;
    if (!isfinite(dist_sq))
        return fail(s);

    bool reached = dist_sq < 36.0f;
    if (!reached) {
        reached = sign(v.speed.x) == sign(v.max_speed.x) &&
                  sign(v.speed.y) == sign(v.max_speed.y) &&
                  sign(v.speed.z) == sign(v.max_speed.z) &&
                  dist_sq > s->last_dist_sq;
        s->last_dist_sq = dist_sq; /* strict <36 path does not write history */
    }
    if (reached) {
        if (!leave_nested_run(s, e))
            return false;
        s->stage = MARVEL_RUN_NESTED_IDLE;
        /* EndRunning on BugRank01 is empty. Nested Idle resets displacement
         * and starts Idle; normal completion has not stopped the RunIn action. */
        return reset_displacement(s, e) &&
               flag(s, e, MARVEL_RUN_START_NESTED_IDLE, true);
    }

    /* ParisMath.NormalizedOrZero wraps FNA Vector2.Normalize:
     * 1 / (float)Math.Sqrt(lengthSquared), then multiply componentwise.
     * The positive length is already guaranteed by the near-arrival path. */
    float inverse_len = 1.0f/(float)sqrt((double)dist_sq);
    float target = s->config.run_speed * v.movement_speed_factor;
    float accel = fabsf(s->config.run_acceleration * v.movement_speed_factor);
    MarvelRunVec3 movement = {(dx*inverse_len)*target, (dy*inverse_len)*target, accel};
    if (!finite_vec(movement))
        return fail(s);
    if (!emit(s, e, MARVEL_RUN_MOVE, movement, true))
        return false;
    return fabsf(movement.x) < 1.0f ||
           flag(s, e, MARVEL_RUN_SET_FACING, movement.x >= 0.0f);
}

static bool restore_playfield(MarvelRunSpawn *s, const MarvelRunEnvironment *e)
{
    if (!s->playfield_disabled)
        return true;
    if (!flag(s, e, MARVEL_RUN_UPDATE_SPAWN_FLOOR, true) ||
        !flag(s, e, MARVEL_RUN_ENABLE_PLAYFIELD, true))
        return false;
    s->playfield_disabled = false;
    return true;
}

static bool stop_current_action(MarvelRunSpawn *s, const MarvelRunEnvironment *e)
{
    if (s->stage == MARVEL_RUN_TRAVERSING || s->stage == MARVEL_RUN_NESTED_IDLE) {
        /* Interrupt while RunIn is current. On natural advance this action is
         * already skipped by PlayNextActions, so this branch is not called. */
        if (!flag(s, e, MARVEL_RUN_CLEAR_SEEK, true))
            return false;
        s->seek_present = false;
        s->last_dist_sq = FLT_MAX;
    } else if (s->stage == MARVEL_RUN_ATTACK_ON_STACK) {
        if (!flag(s, e, MARVEL_RUN_IGNORE_REPLICATED_POSITION, false))
            return false;
    }
    return restore_playfield(s, e);
}

bool marvel_run_spawn_reset_for_message36(MarvelRunSpawn *s,
                                            const MarvelRunEnvironment *e)
{
    MarvelRunActorView v;
    if (!observe(s, e, &v) || !v.authority || v.dead || v.entered_combat ||
        (s->stage != MARVEL_RUN_FRESH && s->stage != MARVEL_RUN_WAIT_TRIGGER))
        return fail(s);
    /* Both cold states have no interruptible RunIn. If WaitTrigger has
     * disabled playfield, Reset/Stop still forces the real collision update. */
    if (!restore_playfield(s, e))
        return false;
    s->stage = MARVEL_RUN_FRESH;
    return true;
}

bool marvel_run_spawn_outer_tick(MarvelRunSpawn *s, const MarvelRunEnvironment *e)
{
    if (!s || s->fault)
        return false;
    if (s->outer_exit_seen || s->stage != MARVEL_RUN_NESTED_IDLE)
        return true;
    MarvelRunActorView v;
    if (!observe(s, e, &v))
        return false;

    /* Current delayed RunIn is advanced past, not stopped. Position mode 0
     * Attack is immediate; its outer FSM transition can interrupt us inline. */
    if (s->config.route == MARVEL_RUN_140_ATTACK) {
        s->stage = MARVEL_RUN_ATTACK_ON_STACK;
        if (!finite_vec(v.position) ||
            !emit(s, e, MARVEL_RUN_SET_POSITION, v.position, true) ||
            !flag(s, e, MARVEL_RUN_START_FIXED_ATTACK, true) ||
            !flag(s, e, MARVEL_RUN_IGNORE_REPLICATED_POSITION, true) ||
            !flag(s, e, MARVEL_RUN_IGNORE_REPLICATED_POSITION, false))
            return fail(s);
    }
    s->stage = MARVEL_RUN_EXHAUSTED;
    if (!restore_playfield(s, e) || !observe(s, e, &v))
        return false;
    return s->outer_exit_seen || !v.authority || v.outer_changed ||
           flag(s, e, MARVEL_RUN_REQUEST_PENDING, true);
}

bool marvel_run_camera_collision_ready(const MarvelRunActorView *v)
{
    if (!v || v->dead || !v->visible_on_screen || !v->keep_on_screen ||
        !v->can_collide_camera || !v->camera_resolved ||
        (v->collision_mask & CAMERA_BIT) || v->collision_rect_width <= 0 ||
        !isfinite(v->position.x) || !isfinite(v->camera_x) ||
        !isfinite(v->camera_width) || v->camera_width <= 0.0f)
        return false;
    float left = v->position.x + (float)v->collision_rect_x;
    float right = left + (float)v->collision_rect_width;
    float camera_right = v->camera_x + v->camera_width;
    return left > v->camera_x && right < camera_right;
}

bool marvel_run_spawn_outer_exit(MarvelRunSpawn *s, const MarvelRunEnvironment *e)
{
    MarvelRunActorView v;
    if (!observe(s, e, &v))
        return false;
    if (s->outer_exit_seen)
        return true;
    s->outer_exit_seen = true;
    const bool interrupted = s->stage != MARVEL_RUN_EXHAUSTED;
    if (interrupted) {
        if (!stop_current_action(s, e))
            return false;
        if (s->stage == MARVEL_RUN_TRAVERSING && !leave_nested_run(s, e))
            return false;
    }
    /* EnterCombat tests Active/previous latch before any effect. It does not
     * independently gate the latch on death; only the camera bit does. */
    if (!observe(s, e, &v))
        return false;
    if (!v.entered_combat && v.active) {
        if (!(v.collision_mask & PLAYFIELD_BIT) ||
            !flag(s, e, MARVEL_RUN_INITIAL_COOLDOWN, true) ||
            !observe(s, e, &v))
            return fail(s);
        if ((marvel_run_camera_collision_ready(&v) &&
             !flag(s, e, MARVEL_RUN_ENABLE_CAMERA_COLLISION, true)) ||
            !flag(s, e, MARVEL_RUN_COMBAT_TRIGGER, true) ||
            !flag(s, e, MARVEL_RUN_MARK_ENTERED_COMBAT, true))
            return false;
    }
    return stop_current_action(s, e); /* actual Exit also stops the sequence */
}

bool marvel_run_spawn_post_tick(MarvelRunSpawn *s, const MarvelRunEnvironment *e)
{
    MarvelRunActorView v;
    if (!observe(s, e, &v))
        return false;
    if (s->outer_exit_seen || !s->playfield_disabled ||
        s->stage == MARVEL_RUN_FRESH || s->stage == MARVEL_RUN_EXHAUSTED ||
        !v.displacement_enabled)
        return true;
    if (!isfinite(v.speed.z))
        return fail(s);
    return v.speed.z > 0.0f || flag(s, e, MARVEL_RUN_UPDATE_SPAWN_FLOOR, false);
}

bool marvel_run_spawn_floor_change(int32_t height, float actor_z, float body_z,
                                  MarvelRunFloorChange *out)
{
    if (!out || !isfinite(actor_z) || !isfinite(body_z))
        return false;
    *out = (MarvelRunFloorChange){0};
    float floor = height == 32767 || height < 0 ? 0.0f : (float)height;
    float sampled_z = fminf(actor_z, body_z);
    if (sampled_z < floor)
        *out = (MarvelRunFloorChange){true, true, sampled_z, floor};
    else if (sampled_z == floor)
        *out = (MarvelRunFloorChange){.write_collision_z=true, .collision_z=-0.001f};
    return true;
}
