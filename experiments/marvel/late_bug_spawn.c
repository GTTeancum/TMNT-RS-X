#include "late_bug_spawn.h"

#include <math.h>

static bool finite_vec(MarvelLateVec v)
{
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

static float axis(float a)
{
    return fabsf(a) < 1.0e-7f ? 0.0f : a;
}

static bool airborne(MarvelLatePhase p)
{
    return p == MARVEL_LATE_DROP_FALL || p == MARVEL_LATE_JUMP_FALL;
}

static MarvelLateClip start_clip(float vz, float apex)
{
    return vz > 0.0f ? (vz < apex ? MARVEL_LATE_CLIP_APEX : MARVEL_LATE_CLIP_UP)
                     : MARVEL_LATE_CLIP_DOWN;
}

static MarvelLateCommand launch(MarvelLateSpawn *s, bool right)
{
    const float radians = 0.01745329238474369f;
    const float h = radians * s->cfg.horizontal_degrees;
    const float v = radians * s->cfg.vertical_degrees;
    const float horizontal_x = axis((float)cos((double)h));
    const float horizontal_y = axis((float)sin((double)h));
    const float elevation_x = axis((float)cos((double)v));
    const float elevation_y = axis((float)sin((double)v));
    MarvelLateCommand c = {0};
    c.events = MARVEL_LATE_JUMP;
    c.write_motion = c.play_clip = c.disable_passive_motion = true;
    c.velocity.x = ((elevation_x * horizontal_x) * (right ? 1.0f : -1.0f)) * s->cfg.speed;
    c.velocity.y = (elevation_x * horizontal_y) * s->cfg.speed;
    c.velocity.z = elevation_y * s->cfg.speed;
    c.acceleration.z = s->cfg.gravity_z;
    c.max_speed = (MarvelLateVec){c.velocity.x, c.velocity.y, s->cfg.gravity_max_speed};
    c.clip = start_clip(c.velocity.z, s->cfg.apex_speed);
    s->phase = MARVEL_LATE_JUMP_FALL;
    s->waiting_for_collision_update = true;
    return c;
}

bool marvel_late_spawn_init(MarvelLateSpawn *s, const MarvelLateSpawnConfig *cfg)
{
    if (!s || !cfg ||
        (cfg->kind != MARVEL_LATE_DROP_BOUNCE && cfg->kind != MARVEL_LATE_HOP) ||
        !isfinite(cfg->logical_height) || cfg->logical_height <= 0.0f ||
        !isfinite(cfg->vertical_degrees) || !isfinite(cfg->horizontal_degrees) ||
        !isfinite(cfg->speed) || cfg->speed <= 0.0f ||
        !isfinite(cfg->gravity_z) || cfg->gravity_z <= 0.0f ||
        !isfinite(cfg->gravity_max_speed) || cfg->gravity_max_speed >= 0.0f ||
        !isfinite(cfg->apex_speed) || cfg->apex_speed < 0.0f)
        return false;
    *s = (MarvelLateSpawn){0};
    s->cfg = *cfg;
    s->initialized = true;
    return true;
}

MarvelLateCommand marvel_late_spawn_prepare(MarvelLateSpawn *s)
{
    MarvelLateCommand c = {0};
    if (!s || !s->initialized || s->phase != MARVEL_LATE_DORMANT)
        return c;
    s->phase = MARVEL_LATE_WAIT_TRIGGER;
    c.events = MARVEL_LATE_PLAYFIELD_OFF;
    return c;
}

MarvelLateCommand marvel_late_spawn_start(MarvelLateSpawn *s, MarvelLateBody body, bool right)
{
    MarvelLateCommand c = {0};
    if (!s || s->phase != MARVEL_LATE_WAIT_TRIGGER || !finite_vec(body.position) ||
        !finite_vec(body.velocity))
        return c;
    if (s->cfg.kind == MARVEL_LATE_HOP)
        return launch(s, right);
    s->phase = MARVEL_LATE_DROP_FALL;
    s->waiting_for_collision_update = true;
    s->fall_target_z = body.position.z;
    c.events = MARVEL_LATE_DROP;
    c.write_position = c.play_clip = true;
    c.position = body.position;
    c.position.z = s->cfg.logical_height + 20.0f;
    c.clip = start_clip(body.velocity.z, s->cfg.apex_speed);
    return c;
}

MarvelLateCommand marvel_late_spawn_outer_tick(MarvelLateSpawn *s, bool right)
{
    MarvelLateCommand c = {0};
    if (!s) return c;
    if (s->phase == MARVEL_LATE_BETWEEN)
        return launch(s, right);
    if (s->phase == MARVEL_LATE_ACTION_COMPLETE) {
        s->phase = MARVEL_LATE_FINISHING;
        c.events = MARVEL_LATE_PLAYFIELD_RESTORE;
    }
    return c;
}

static MarvelLateCommand land(MarvelLateSpawn *s)
{
    MarvelLateCommand c = {0};
    const bool first = s->phase == MARVEL_LATE_DROP_FALL;
    s->phase = first ? MARVEL_LATE_FIRST_LAND : MARVEL_LATE_FINAL_LAND;
    s->fall_target_z = 0.0f; /* JumpFall FSM Exit resets the target. */
    s->waiting_for_collision_update = false;
    c.events = first ? MARVEL_LATE_FIRST_TOUCHDOWN : MARVEL_LATE_FINAL_TOUCHDOWN;
    c.write_motion = true; /* Speed, acceleration, and maximum all zero. */
    c.play_clip = s->cfg.has_land_clip;
    c.clip = MARVEL_LATE_CLIP_LAND;
    return c;
}

MarvelLateCommand marvel_late_spawn_nested_tick(MarvelLateSpawn *s, MarvelLateBody body)
{
    MarvelLateCommand c = {0};
    if (!s || !finite_vec(body.position) || !finite_vec(body.velocity))
        return c;
    if (s->phase == MARVEL_LATE_FIRST_LAND || s->phase == MARVEL_LATE_FINAL_LAND) {
        const bool first = s->phase == MARVEL_LATE_FIRST_LAND;
        if (s->cfg.has_land_clip && (body.clip != MARVEL_LATE_CLIP_LAND || !body.clip_finished))
            return c;
        s->phase = first ? MARVEL_LATE_BETWEEN : MARVEL_LATE_ACTION_COMPLETE;
        c.events = first ? MARVEL_LATE_FIRST_LAND_DONE : MARVEL_LATE_FINAL_LAND_DONE;
        c.write_motion = c.play_clip = true;
        c.clip = MARVEL_LATE_CLIP_IDLE;
        c.acceleration.z = s->cfg.gravity_z;
        c.max_speed.z = s->cfg.gravity_max_speed;
        return c;
    }
    if (!airborne(s->phase) || !body.enabled)
        return c;
    if (s->waiting_for_collision_update) {
        s->waiting_for_collision_update = false;
        return c;
    }
    if (body.grounded && body.velocity.z <= 0.0f)
        return land(s);
    c.clip = body.clip;
    if (body.velocity.z > 0.0f)
        c.clip = (body.velocity.z < s->cfg.apex_speed && body.clip == MARVEL_LATE_CLIP_UP) ?
                 MARVEL_LATE_CLIP_APEX : MARVEL_LATE_CLIP_UP;
    else if (body.clip == MARVEL_LATE_CLIP_APEX && body.clip_finished)
        c.clip = MARVEL_LATE_CLIP_DOWN;
    c.play_clip = c.clip != body.clip;
    return c;
}

MarvelLateFloor marvel_late_spawn_floor(bool known, float height, float actor_z,
                                         float rigid_z, float vz, bool enabled, bool force)
{
    MarvelLateFloor floor = {0};
    float base, lo;
    if (!known || !isfinite(height) || !isfinite(actor_z) || !isfinite(rigid_z) ||
        !isfinite(vz) || (!force && (!enabled || vz > 0.0f)))
        return floor;
    if (height == 32767.0f) height = 0.0f; /* Actual engine sentinel, not 'unknown'. */
    base = fmaxf(0.0f, height);
    lo = fminf(actor_z, rigid_z);
    if (lo < base) {
        floor.set_collision_z = floor.set_body_z = true;
        floor.collision_z = lo;
        floor.body_z = base;
    } else if (lo == base) {
        floor.set_collision_z = true;
        floor.collision_z = -0.001f;
    }
    return floor;
}

MarvelLateCommand marvel_late_spawn_post_tick_rescue(MarvelLateSpawn *s, MarvelLateBody body,
                                                      bool verified_target)
{
    MarvelLateCommand c = {0};
    float target;
    if (!s || !airborne(s->phase) || !verified_target || !finite_vec(body.position) ||
        !(body.position.z < s->fall_target_z))
        return c;
    target = s->fall_target_z;
    c = land(s);
    c.events |= MARVEL_LATE_RESCUE;
    c.write_position = true;
    c.position = body.position;
    c.position.z = target;
    return c;
}

MarvelLateCommand marvel_late_spawn_enter_combat(MarvelLateSpawn *s, bool active,
                                                   bool authority, bool unchanged,
                                                   bool restored)
{
    MarvelLateCommand c = {0};
    if (s && s->phase == MARVEL_LATE_FINISHING && active && authority && unchanged && restored) {
        s->phase = MARVEL_LATE_COMBAT;
        c.events = MARVEL_LATE_ENTER_COMBAT;
    }
    return c;
}
