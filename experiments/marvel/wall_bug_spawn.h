#ifndef MARVEL_WALL_BUG_SPAWN_H
#define MARVEL_WALL_BUG_SPAWN_H

#include <stdbool.h>
#include <stdint.h>

typedef struct MarvelWallVec {
    float x, y, z;
} MarvelWallVec;

typedef struct MarvelWallBugConfig {
    MarvelWallVec origin;
    float horizontal_degrees, elevation_degrees, jump_speed;
    float gravity_z, gravity_max_speed, jump_peak_speed;
    bool facing_right, has_land_animation;
} MarvelWallBugConfig;

typedef enum MarvelWallBugPhase {
    MARVEL_WALL_BUG_DORMANT,
    MARVEL_WALL_BUG_WAIT_CAMERA,
    MARVEL_WALL_BUG_AIRBORNE,
    MARVEL_WALL_BUG_LANDING,
    MARVEL_WALL_BUG_COMBAT_READY
} MarvelWallBugPhase;

typedef enum MarvelWallBugClip {
    MARVEL_WALL_CLIP_NONE,
    MARVEL_WALL_CLIP_SPAWN_WALL,
    MARVEL_WALL_CLIP_FALL,
    MARVEL_WALL_CLIP_JUMP_UP,
    MARVEL_WALL_CLIP_JUMP_APEX,
    MARVEL_WALL_CLIP_JUMP_DOWN,
    MARVEL_WALL_CLIP_LAND
} MarvelWallBugClip;

enum {
    MARVEL_WALL_EVENT_SPAWN_WALL = 1u << 0,
    MARVEL_WALL_EVENT_SPAWN_FALL = 1u << 1,
    MARVEL_WALL_EVENT_LAUNCH = 1u << 2,
    MARVEL_WALL_EVENT_CLIP_CHANGED = 1u << 3,
    MARVEL_WALL_EVENT_LANDED = 1u << 4,
    MARVEL_WALL_EVENT_RESCUED = 1u << 5,
    MARVEL_WALL_EVENT_ENTER_COMBAT = 1u << 6
};

typedef struct MarvelWallBug {
    const MarvelWallBugConfig *config; /* Must outlive this runtime. */
    MarvelWallBugPhase phase;
    MarvelWallBugClip clip;
    MarvelWallVec position, velocity, acceleration, max_speed;
    bool wait_for_collision_update;
    bool use_playfield_passive_speed;
} MarvelWallBug;

typedef struct MarvelWallBugPhysicsSample {
    MarvelWallVec position, velocity;
    bool displacement_enabled;
    bool grounded; /* Retail IsOnGround-equivalent, not height == 0. */
    bool current_animation_finished;
} MarvelWallBugPhysicsSample;

/* All event returns are edge-triggered. Zero means no transition/event. */
bool marvel_wall_bug_init(MarvelWallBug *bug, const MarvelWallBugConfig *config);
uint32_t marvel_wall_bug_prepare(MarvelWallBug *bug);
/* The scene must authenticate camera authority, target, and wave before calling. */
uint32_t marvel_wall_bug_camera_wave_start(MarvelWallBug *bug);
/* Called with measured post-collision body state, once per enabled world tick.
 * If LANDED, apply its output velocity/acceleration/max_speed to the body. */
uint32_t marvel_wall_bug_after_collision(MarvelWallBug *bug,
                                       MarvelWallBugPhysicsSample sample);
/* Optional separate retail PostTick rescue path. Supply the live target Z. */
uint32_t marvel_wall_bug_post_tick_rescue(MarvelWallBug *bug, float floor_target_z);
/* Only call on the LANDING actor's own subsequent tick, with the signal from
 * the actual selected Land clip, not from the previous airborne animation.
 * On ENTER_COMBAT apply the restored grounded gravity/max-speed to the body. */
uint32_t marvel_wall_bug_land_tick(MarvelWallBug *bug, bool land_clip_finished);

#endif
