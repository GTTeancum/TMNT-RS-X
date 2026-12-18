#ifndef MARVEL_HAMMER_RETURN_STEERING_H
#define MARVEL_HAMMER_RETURN_STEERING_H

#include "projectile.h"
#include <math.h>

static inline float marvel_return_vector_length(Vec3 v)
{
    const float xx = v.x * v.x;
    const float yy = v.y * v.y;
    const float xy = xx + yy;
    const float zz = v.z * v.z;
    const float xyz = xy + zz;
    return (float)sqrt((double)xyz);
}

static inline Vec3 marvel_hammer_return_velocity(
    Vec3 retained_launch_max_speed, Vec3 projectile_pos, Vec3 actual_owner_pos)
{
    const float magnitude = marvel_return_vector_length(retained_launch_max_speed);
    const Vec3 target = {
        actual_owner_pos.x + 0.0f,
        actual_owner_pos.y + 0.0f,
        actual_owner_pos.z + 52.0f
    };
    Vec3 dir = { target.x - projectile_pos.x,
                 target.y - projectile_pos.y,
                 target.z - projectile_pos.z };
    if (dir.x != 0.0f || dir.y != 0.0f || dir.z != 0.0f) {
        const float inverse = 1.0f / marvel_return_vector_length(dir);
        dir.x *= inverse;
        dir.y *= inverse;
        dir.z *= inverse;
    }
    return (Vec3){ dir.x * magnitude, dir.y * magnitude, dir.z * magnitude };
}

#endif
