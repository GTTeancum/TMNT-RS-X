#ifndef MARVEL_WEB_PRESENTATION_GEOMETRY_H
#define MARVEL_WEB_PRESENTATION_GEOMETRY_H
#include "scene.h"
#include <limits.h>
#include <math.h>
#include <stdint.h>

typedef struct {
    Vec3 actor_world, swing_start_world;
    Vec3 active_frame_swing_point_world; /* actual GetAnchorPoint("SwingPoint",true,true) results */
    Vec3 normal_visual_offset, kick_visual_offset;
    bool swing_point_present, swinging_kick_state, facing_right;
    bool actor_owner;
    float actual_actor_render_priority;
    Vec2 renderer_offset;
} MarvelWebSwingDrawSource;

typedef struct {
    int32_t anchor_x, anchor_y, length, thickness;
    float angle, origin_x, origin_y, render_priority;
    uint8_t rgba[4];
} MarvelWebSwingLine;

static inline bool marvel_web_snap_even(float x, int32_t *out)
{
    if (!isfinite(x)) return false;
    double lower = floor((double)x);
    const double fraction = (double)x - lower;
    if (fraction > 0.5 || (fraction == 0.5 && fmod(lower, 2.0) != 0.0)) lower += 1.0;
    if (lower < (double)INT32_MIN || lower > (double)INT32_MAX) return false;
    *out = (int32_t)lower;
    return true;
}

static inline bool marvel_web_swing_white_line(const MarvelWebSwingDrawSource *live, MarvelWebSwingLine *out)
{
    if (!live || !out) return false;
    const Vec3 from = live->swing_point_present ?
        live->active_frame_swing_point_world : live->actor_world;
    const Vec3 offset = live->swinging_kick_state ? live->kick_visual_offset : live->normal_visual_offset;
    const Vec3 far = {
        live->swing_start_world.x + (live->facing_right ? offset.x : -offset.x),
        live->swing_start_world.y + offset.y,
        live->swing_start_world.z + offset.z
    };
    int32_t x1, y1, x2, y2;
    if (!marvel_web_snap_even(from.x + live->renderer_offset.x, &x1) ||
        !marvel_web_snap_even((from.y - from.z) + live->renderer_offset.y, &y1) ||
        !marvel_web_snap_even(far.x + live->renderer_offset.x, &x2) ||
        !marvel_web_snap_even((far.y - far.z) + live->renderer_offset.y, &y2)) return false;
    const float dx = (float)x2 - (float)x1, dy = (float)y2 - (float)y1;
    const float squared_x = dx * dx, squared_y = dy * dy;
    const float squared_distance = squared_x + squared_y;
    const float length = (float)sqrt((double)squared_distance);
    const float priority = live->actor_owner ? live->actual_actor_render_priority : 1.0f;
    if (!isfinite(length) || !isfinite(priority) || length < 1.0f ||
        (double)length > (double)INT32_MAX) return false;
    *out = (MarvelWebSwingLine){.anchor_x = x1, .anchor_y = y1,
        .length = (int32_t)length, .thickness = 1,
        .angle = (float)atan2((double)dy, (double)dx),
        .origin_x = 0.0f, .origin_y = 0.5f, .render_priority = priority,
        .rgba = {255u, 255u, 255u, 255u}};
    return true;
}

typedef struct {
    Vec2 world_anchor_2d;
    bool sprite_flipped;
    float render_priority;
} MarvelWebPullTip;

/* Active-refresh transform only, NOT a replacement for stored break/retract animator
 * position. Retain actual cached transform and call-site gates in other states. */
static inline bool marvel_web_pull_active_tip(Vec3 world, Vec3 resolved_offset,
    bool anchor_present, bool facing_right, bool horizontal_flipped,
    int32_t already_clamped_length, int32_t authored_grab_front_offset,
    float actor_render_priority, bool has_cached_tip_priority, float cached_tip_priority,
    MarvelWebPullTip *out)
{
    if (!out || !anchor_present || already_clamped_length < 0) return false;
    const int64_t d = ((int64_t)already_clamped_length - authored_grab_front_offset + 16) *
        (facing_right ? 1 : -1);
    if (d < INT32_MIN || d > INT32_MAX) return false;
    const float x = (world.x + resolved_offset.x) + (float)(int32_t)d;
    const float y = (world.y + resolved_offset.y) - (world.z + resolved_offset.z);
    const float priority = (has_cached_tip_priority ? cached_tip_priority : actor_render_priority) - 0.0001f;
    if (!isfinite(x) || !isfinite(y) || !isfinite(priority)) return false;
    *out = (MarvelWebPullTip){.world_anchor_2d = {x, y},
        .sprite_flipped = horizontal_flipped, .render_priority = priority};
    return true;
}
#endif
