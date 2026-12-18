#ifndef MARVEL_PROJECTILE_SPIN_ORBIT_SAMPLE_H
#define MARVEL_PROJECTILE_SPIN_ORBIT_SAMPLE_H

#include "gametypes.h"
#include <math.h>

typedef struct {
    Vec3 position;
    float completed_turns;
} MarvelSpinOrbitSample;

static inline float marvel_spin_entry_angle_radians(float source_degrees)
{
    const float numerator = source_degrees * 0x1.921fb6p+1f;
    return numerator / 180.0f;
}

static inline MarvelSpinOrbitSample marvel_spin_orbit_sample(
    float actual_spin_time, float entry_angle_radians,
    float spin_speed, float spin_acceleration,
    float stored_radius_x, float stored_radius_y,
    float grow_x, float grow_y, float stored_spin_height,
    Vec3 actual_target_position)
{
    const float rate_delta = actual_spin_time * spin_acceleration;
    const float rate = spin_speed + rate_delta;
    const float radius_dx = actual_spin_time * grow_x;
    const float radius_x = stored_radius_x + radius_dx;
    const float radius_dy = actual_spin_time * grow_y;
    const float radius_y = stored_radius_y + radius_dy;
    const float angle_delta = rate * actual_spin_time;
    const float radians = angle_delta + entry_angle_radians;
    const float for_turns = radians - entry_angle_radians;
    const float turns = for_turns / 0x1.921fb6p+2f;
    const float unit_x = (float)cos((double)radians);
    const float x = unit_x * radius_x;
    const float unit_y = (float)sin((double)radians);
    const float y = unit_y * radius_y;
    return (MarvelSpinOrbitSample){ {
        actual_target_position.x + x,
        actual_target_position.y + y,
        actual_target_position.z + stored_spin_height
    }, turns };
}

#endif
