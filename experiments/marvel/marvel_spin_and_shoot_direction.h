#ifndef MARVEL_SPIN_AND_SHOOT_DIRECTION_H
#define MARVEL_SPIN_AND_SHOOT_DIRECTION_H

#include "gametypes.h"
#include <stdbool.h>

static inline void marvel_spinandshoot_face_release(
    bool target_facing_right, Vec3 *stored_throw_direction,
    Vec3 *stored_speed, Vec3 *stored_max_speed)
{
    if ((stored_throw_direction->x > 0.0f) == target_facing_right)
        return;
    stored_throw_direction->x *= -1.0f;
    stored_speed->x *= -1.0f;
    stored_speed->y *= -1.0f;
    stored_speed->z *= -1.0f;
    stored_max_speed->x *= -1.0f;
    stored_max_speed->y *= -1.0f;
    stored_max_speed->z *= -1.0f;
}

#endif
