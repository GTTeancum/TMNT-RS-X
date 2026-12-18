#ifndef MARVEL_SENTINEL_HOMING_MOTION_GATES_H
#define MARVEL_SENTINEL_HOMING_MOTION_GATES_H

#include "gametypes.h"
#include <stdbool.h>

/* Actual derived StateIdle after inherited Tick has returned. */
static inline bool marvel_sentinel_cannon_decel_crossed(
    float entry_age, float live_age_after_base, float authored_duration)
{
    return entry_age < authored_duration && live_age_after_base >= authored_duration;
}

/* Actual virtual movement calls this on its owning current age, not the
 * post-base age pair above. In source an unordered compare enters. */
static inline bool marvel_sentinel_enters_homing_motion(
    float live_age, float authored_duration)
{
    return !(live_age < authored_duration);
}

/* Use only after the motion gate. If has_actual_target is false its
 * position is ignored. Actual native maxSpeed Vec3 is separate downstream. */
static inline float marvel_sentinel_homing_maximum(
    bool has_actual_target, Vec3 actual_target_position,
    Vec3 actual_self_position, Vec3 actual_body_speed,
    float retained_regular_max, float authored_slow_down_speed)
{
    if (!has_actual_target)
        return authored_slow_down_speed;
    const float dx = actual_target_position.x - actual_self_position.x;
    const float dy = actual_target_position.y - actual_self_position.y;
    const float dz = actual_target_position.z - actual_self_position.z;
    const float x = dx * actual_body_speed.x;
    const float y = dy * actual_body_speed.y;
    const float z = dz * actual_body_speed.z;
    const float xy = x + y;
    const float dot = xy + z;
    return dot > 0.0f ? retained_regular_max : authored_slow_down_speed;
}

#endif
