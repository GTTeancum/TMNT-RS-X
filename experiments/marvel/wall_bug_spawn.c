/* Portable original model of the owned game's BugOnWall sequence.
 * This module does not integrate motion, find a floor, or select an attack. */
#include "wall_bug_spawn.h"
#include <math.h>
#include <stddef.h>

static const MarvelWallVec zero_vec = {0.0f, 0.0f, 0.0f};

static bool finite_vec(MarvelWallVec v)
{
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

static uint32_t set_clip(MarvelWallBug *bug, MarvelWallBugClip clip)
{
    if (bug->clip == clip)
        return 0;
    bug->clip = clip;
    return MARVEL_WALL_EVENT_CLIP_CHANGED;
}

bool marvel_wall_bug_init(MarvelWallBug *bug, const MarvelWallBugConfig *config)
{
    if (!bug || !config || !finite_vec(config->origin) ||
        !isfinite(config->horizontal_degrees) ||
        !isfinite(config->elevation_degrees) ||
        !isfinite(config->jump_speed) || config->jump_speed < 0.0f ||
        !isfinite(config->gravity_z) || !isfinite(config->gravity_max_speed) ||
        !isfinite(config->jump_peak_speed))
        return false;

    *bug = (MarvelWallBug){0};
    bug->config = config;
    bug->position = config->origin;
    bug->use_playfield_passive_speed = true;
    return true;
}

uint32_t marvel_wall_bug_prepare(MarvelWallBug *bug)
{
    if (!bug || !bug->config || bug->phase != MARVEL_WALL_BUG_DORMANT)
        return 0;
    bug->phase = MARVEL_WALL_BUG_WAIT_CAMERA;
    return set_clip(bug, MARVEL_WALL_CLIP_SPAWN_WALL) |
           MARVEL_WALL_EVENT_SPAWN_WALL;
}

static float retail_axis(float v)
{
    return fabsf(v) < 1.0e-7f ? 0.0f : v;
}

uint32_t marvel_wall_bug_camera_wave_start(MarvelWallBug *bug)
{
    if (!bug || !bug->config || bug->phase != MARVEL_WALL_BUG_WAIT_CAMERA)
        return 0;

    const MarvelWallBugConfig *const c = bug->config;
    const float to_radians = 0.01745329251994329577f;
    const float h = c->horizontal_degrees * to_radians;
    const float e = c->elevation_degrees * to_radians;
    const float horiz = retail_axis(cosf(e));
    MarvelWallVec launch = {
        (c->facing_right ? 1.0f : -1.0f) * horiz *
            retail_axis(cosf(h)) * c->jump_speed,
        horiz * retail_axis(sinf(h)) * c->jump_speed,
        retail_axis(sinf(e)) * c->jump_speed
    };

    bug->velocity = launch;
    bug->max_speed = (MarvelWallVec){launch.x, launch.y, c->gravity_max_speed};
    bug->acceleration = (MarvelWallVec){0.0f, 0.0f, c->gravity_z};
    bug->use_playfield_passive_speed = false;
    bug->wait_for_collision_update = true;
    bug->phase = MARVEL_WALL_BUG_AIRBORNE;

    /* StartPostSpawn issues Fall first; PlayAnimation action completes
     * immediately and the jump-fall entry can replace it in the same call. */
    MarvelWallBugClip clip = MARVEL_WALL_CLIP_JUMP_DOWN;
    if (launch.z > 0.0f)
        clip = launch.z < c->jump_peak_speed ? MARVEL_WALL_CLIP_JUMP_APEX :
                                             MARVEL_WALL_CLIP_JUMP_UP;
    return MARVEL_WALL_EVENT_SPAWN_FALL | MARVEL_WALL_EVENT_LAUNCH |
           set_clip(bug, clip);
}

static uint32_t begin_land(MarvelWallBug *bug)
{
    bug->phase = MARVEL_WALL_BUG_LANDING;
    bug->velocity = zero_vec;
    bug->acceleration = zero_vec;
    bug->max_speed = zero_vec;
    bug->wait_for_collision_update = false;
    return MARVEL_WALL_EVENT_LANDED |
           (bug->config->has_land_animation ?
               set_clip(bug, MARVEL_WALL_CLIP_LAND) : 0);
}

uint32_t marvel_wall_bug_after_collision(MarvelWallBug *bug,
                                       MarvelWallBugPhysicsSample sample)
{
    if (!bug || !bug->config || bug->phase != MARVEL_WALL_BUG_AIRBORNE ||
        !finite_vec(sample.position) || !finite_vec(sample.velocity))
        return 0;

    bug->position = sample.position;
    bug->velocity = sample.velocity;
    if (!sample.displacement_enabled)
        return 0;

    /* Enabled displacement must get a collision update after entering
     * jump-fall. A stale on-ground state cannot finish the launch. */
    if (bug->wait_for_collision_update) {
        bug->wait_for_collision_update = false;
        return 0;
    }
    if (sample.grounded && sample.velocity.z <= 0.0f)
        return begin_land(bug);

    if (sample.velocity.z > 0.0f) {
        if (sample.velocity.z < bug->config->jump_peak_speed &&
            bug->clip == MARVEL_WALL_CLIP_JUMP_UP)
            return set_clip(bug, MARVEL_WALL_CLIP_JUMP_APEX);
        return set_clip(bug, MARVEL_WALL_CLIP_JUMP_UP);
    }
    if (bug->clip == MARVEL_WALL_CLIP_JUMP_APEX &&
        sample.current_animation_finished)
        return set_clip(bug, MARVEL_WALL_CLIP_JUMP_DOWN);
    return 0;
}

uint32_t marvel_wall_bug_post_tick_rescue(MarvelWallBug *bug, float floor_target_z)
{
    if (!bug || !bug->config || bug->phase != MARVEL_WALL_BUG_AIRBORNE ||
        !isfinite(floor_target_z) || !(bug->position.z < floor_target_z))
        return 0;
    bug->position.z = floor_target_z;
    return begin_land(bug) | MARVEL_WALL_EVENT_RESCUED;
}

uint32_t marvel_wall_bug_land_tick(MarvelWallBug *bug, bool land_clip_finished)
{
    if (!bug || !bug->config || bug->phase != MARVEL_WALL_BUG_LANDING ||
        (bug->config->has_land_animation && !land_clip_finished))
        return 0;
    bug->phase = MARVEL_WALL_BUG_COMBAT_READY;
    /* The grounded Enemy restores vertical displacement settings on Land exit. */
    bug->acceleration.z = bug->config->gravity_z;
    bug->max_speed.z = bug->config->gravity_max_speed;
    return MARVEL_WALL_EVENT_ENTER_COMBAT;
}
