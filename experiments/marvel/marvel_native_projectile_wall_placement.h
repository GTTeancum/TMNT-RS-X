#ifndef MARVEL_NATIVE_PROJECTILE_WALL_PLACEMENT_H
#define MARVEL_NATIVE_PROJECTILE_WALL_PLACEMENT_H

#include "scene.h"
#include "physics.h"
#include <limits.h>
#include <math.h>
#include <stdint.h>

typedef enum {
    MARVEL_WALL_FLOOR_UNBOUND = 0,
    MARVEL_WALL_FLOOR_SOURCE_INVALID,
    MARVEL_WALL_FLOOR_SOURCE_EMPTY,
    MARVEL_WALL_FLOOR_CELL
} MarvelWallFloorKind;

typedef struct {
    MarvelWallFloorKind kind;
    int16_t height;
    uint16_t flags;
} MarvelWallFloor;

typedef struct {
    const Scene *actual_scene;
    const CollisionMap *native_map;
    BodyBox live_projectile_box;
    int32_t source_cols, source_rows, source_tile_scale;
    bool allows_spawning_over_pits;
} MarvelWallTypedView;

typedef struct {
    void *ctx;
    /* Authenticates active world, live body generation and matching data.
     * To select the native floor callback it also certifies exact sampling
     * behavior and absence of unrepresented source Invalid sentinel. */
    bool (*admit_actual_view)(void *, const MarvelWallTypedView *);
    MarvelWallFloor (*floor)(void *, const MarvelWallTypedView *, Vec2 actual_xy);
} MarvelWallProvider;

typedef enum {
    MARVEL_WALL_PLACE_UNBOUND = 0,
    MARVEL_WALL_PLACE_INVALID_DOMAIN,
    MARVEL_WALL_PLACE_ACCEPTED,
    MARVEL_WALL_PLACE_SOURCE_ORIGINAL
} MarvelWallPlaceResult;

static inline MarvelWallFloor marvel_wall_native_certified_floor(void *unused,
    const MarvelWallTypedView *view, Vec2 xy)
{
    (void)unused;
    if (!view || !view->actual_scene || !view->native_map ||
        view->actual_scene->map != view->native_map)
        return (MarvelWallFloor){0};
    const CollisionMap *m = view->native_map;
    if (m->width <= 0 || m->height <= 0 || m->tileSize <= 0 ||
        m->width != view->source_cols || m->height != view->source_rows ||
        m->tileSize != view->source_tile_scale || !m->heights || !m->flags ||
        !m->strips[MAP_HEIGHTS] || !m->strips[MAP_FLAGS] ||
        (int64_t)m->width * m->height > INT_MAX ||
        (int64_t)m->width * m->tileSize > INT_MAX ||
        (int64_t)m->height * m->tileSize > INT_MAX)
        return (MarvelWallFloor){0};

    uint16_t flags;
    bool empty;
    const int16_t height = physicsFindFloor(m, view->live_projectile_box, xy.x, xy.y,
        &flags, &empty);
    return (MarvelWallFloor){.kind=empty ? MARVEL_WALL_FLOOR_SOURCE_EMPTY : MARVEL_WALL_FLOOR_CELL,
        .height=height, .flags=flags};
}

static inline bool marvel_wall_int_domain(int64_t x) { return x >= INT32_MIN && x <= INT32_MAX; }
static inline bool marvel_wall_trunc_domain(float x)
{
    return isfinite(x) && (double)x >= (double)INT32_MIN &&
        (double)x < (double)INT32_MAX + 1.0;
}

static inline bool marvel_wall_source_bounds(BodyBox box, int32_t w, int32_t h, Vec2 *xy)
{
    if (!marvel_wall_trunc_domain(xy->x) || !marvel_wall_trunc_domain(xy->y))
        return false;
    /* OffsetExt converts position first, then adds body-local offset. */
    const int64_t bx = (int64_t)(int32_t)xy->x + box.x;
    const int64_t by = (int64_t)(int32_t)xy->y + box.y;
    const int64_t right = bx + box.w, bottom = by + box.h;
    if (!marvel_wall_int_domain(bx) || !marvel_wall_int_domain(by) ||
        !marvel_wall_int_domain(right) || !marvel_wall_int_domain(bottom))
        return false;

    /* Compare original translated box, then clamp origin without
     * subtracting a separate local offset from assigned values. */
    if (bx < 0) xy->x = 0.0f;
    else if (right > w) xy->x = (float)((int64_t)w - box.w);
    if (by < 0) xy->y = 0.0f;
    else if (bottom > h) xy->y = (float)((int64_t)h - box.h);
    return true;
}

static inline bool marvel_wall_floor_points_in_domain(BodyBox box, int32_t layer_h, Vec2 xy)
{
    /* Bounds only on integer conversions consumed by actual samplers;
     * no floor geometry or independent floor probes here. */
    const float left = (float)box.x + xy.x;
    const float right = (float)((int64_t)box.x + box.w - 1) + xy.x;
    const float top = (float)box.y + xy.y;
    const float bottom = (float)((int64_t)box.y + box.h - 1) + xy.y;
    /* Native negative power-of-two tileDivInt negates signed input. */
    return marvel_wall_trunc_domain(left) && marvel_wall_trunc_domain(right) &&
        (double)left > (double)INT32_MIN && (double)right > (double)INT32_MIN &&
        marvel_wall_trunc_domain((float)layer_h - top) &&
        marvel_wall_trunc_domain((float)layer_h - bottom);
}

/* A non-null reverse_xy is a present source direction even if zero. */
static inline MarvelWallPlaceResult marvel_native_projectile_wall_position(
    const MarvelWallTypedView *view, const MarvelWallProvider *provider,
    Vec3 requested, const Vec2 *reverse_xy, bool force_allow_pits, Vec3 *out)
{
    if (!view || !provider || !provider->admit_actual_view || !provider->floor ||
        !provider->admit_actual_view(provider->ctx, view))
        return MARVEL_WALL_PLACE_UNBOUND;
    if (!out || !isfinite(requested.z) ||
        (reverse_xy && (!isfinite(reverse_xy->x) || !isfinite(reverse_xy->y))) ||
        view->source_cols <= 0 || view->source_rows <= 0 || view->source_tile_scale <= 0)
        return MARVEL_WALL_PLACE_INVALID_DOMAIN;

    const int64_t w = (int64_t)view->source_cols * view->source_tile_scale;
    const int64_t h = (int64_t)view->source_rows * view->source_tile_scale;
    const BodyBox box = view->live_projectile_box;
    if (w > INT32_MAX || h > INT32_MAX || box.w < 0 || box.h < 0 ||
        !marvel_wall_int_domain((int64_t)box.x + box.w) ||
        !marvel_wall_int_domain((int64_t)box.y + box.h) ||
        !marvel_wall_int_domain((int64_t)box.x + box.w - 1) ||
        !marvel_wall_int_domain((int64_t)box.y + box.h - 1))
        return MARVEL_WALL_PLACE_INVALID_DOMAIN;

    const uint16_t mask = (view->allows_spawning_over_pits || force_allow_pits) ?
        UINT16_C(0x0300) : UINT16_C(0x0100);
    const unsigned passes = reverse_xy ? 2u : 1u;
    for (unsigned pass = 0; pass < passes; ++pass) {
        const Vec2 dir = (pass == 0 && reverse_xy) ? *reverse_xy : (Vec2){0.0f, 1.0f};
        const Vec2 step = {dir.x * 4.0f, dir.y * 4.0f};
        Vec2 p = {requested.x, requested.y};
        for (unsigned i = 0; i < 32; ++i) {
            if (!marvel_wall_source_bounds(box, (int32_t)w, (int32_t)h, &p) ||
                !marvel_wall_floor_points_in_domain(box, (int32_t)h, p))
                return MARVEL_WALL_PLACE_INVALID_DOMAIN;
            MarvelWallFloor sample = provider->floor(provider->ctx, view, p);
            if (sample.kind == MARVEL_WALL_FLOOR_SOURCE_INVALID) break;
            if (sample.kind == MARVEL_WALL_FLOOR_SOURCE_EMPTY) {
                sample.height = 0;
                sample.flags = UINT16_C(0x0100);
            } else if (sample.kind != MARVEL_WALL_FLOOR_CELL)
                return MARVEL_WALL_PLACE_UNBOUND;
            if ((sample.flags & mask) != 0 && sample.height < INT16_MAX &&
                (float)sample.height - requested.z < 8.0f) {
                *out = (Vec3){p.x, p.y, requested.z};
                return MARVEL_WALL_PLACE_ACCEPTED;
            }
            p.x = p.x + step.x;
            p.y = p.y + step.y;
        }
    }
    *out = requested; /* genuine source failure return, not last candidate */
    return MARVEL_WALL_PLACE_SOURCE_ORIGINAL;
}
#endif
