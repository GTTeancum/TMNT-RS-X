#ifndef MARVEL_BEAM_AXIS_BOX_H
#define MARVEL_BEAM_AXIS_BOX_H

#include "gametypes.h"
#include <stdbool.h>
#include <stdint.h>

enum { MARVEL_BEAM_AXIS_X = 0, MARVEL_BEAM_AXIS_Y = 1 };

static inline unsigned marvel_beam_attack_box_count(bool rotation)
{
    return rotation ? 0u : 1u;
}

static inline bool marvel_beam_i32_point(float x, int32_t *out)
{
    const double d = (double)x;
    if (!(d >= -2147483648.0 && d < 2147483648.0))
        return false;
    *out = (int32_t)x;
    return true;
}

static inline bool marvel_beam_i32_range(int64_t x)
{
    return x >= INT32_MIN && x <= INT32_MAX;
}

static inline bool marvel_beam_axis_box(
    bool rotation, int32_t axis, int32_t thickness,
    float actor_world_x, float clamped_world_emitter_x,
    float clamped_world_emitter_y, float main_anim_position2d_y,
    int32_t *actual_persistent_inflate, Rect *out)
{
    if (!out)
        return false;
    if (rotation || (axis != MARVEL_BEAM_AXIS_X && axis != MARVEL_BEAM_AXIS_Y)) {
        *out = (Rect){0, 0, 0, 0};
        return true;
    }
    if (!actual_persistent_inflate)
        return false;

    const bool horizontal = axis == MARVEL_BEAM_AXIS_X;
    int32_t head, emitter, cross;
    if (!marvel_beam_i32_point(horizontal ? actor_world_x : main_anim_position2d_y, &head) ||
        !marvel_beam_i32_point(horizontal ? clamped_world_emitter_x : clamped_world_emitter_y, &emitter) ||
        !marvel_beam_i32_point(horizontal ? main_anim_position2d_y : actor_world_x, &cross))
        return false;

    /* On finite representable inputs min/max and truncation preserve ordering;
       the original computes min/max in float before converting. */
    const int64_t pad = horizontal ? 16 : *actual_persistent_inflate;
    const int64_t lo = (int64_t)(head < emitter ? head : emitter) - pad;
    const int64_t hi = (int64_t)(head > emitter ? head : emitter) + pad;
    const int64_t along = hi - lo;
    const int64_t across = (int64_t)cross - thickness / 2;
    if (!marvel_beam_i32_range(lo) || !marvel_beam_i32_range(hi) ||
        !marvel_beam_i32_range(along) || !marvel_beam_i32_range(across) ||
        !marvel_beam_i32_range(across + thickness))
        return false;

    if (horizontal)
        *actual_persistent_inflate = 16;
    *out = horizontal ? (Rect){ (int)lo, (int)across, (int)along, thickness }
                      : (Rect){ (int)across, (int)lo, thickness, (int)along };
    return true;
}

#endif
