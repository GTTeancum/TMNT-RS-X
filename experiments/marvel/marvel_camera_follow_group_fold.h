#ifndef MARVEL_CAMERA_FOLLOW_GROUP_FOLD_H
#define MARVEL_CAMERA_FOLLOW_GROUP_FOLD_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <math.h>

typedef struct { float x, y; } MarvelGroupXY;
typedef struct { MarvelGroupXY target; unsigned direction; } MarvelGroupCarry;

static inline unsigned marvel_group_far(MarvelGroupXY c, MarvelGroupXY p)
{
    return (p.x < c.x-192.0f ? 1u : 0u) | (p.x > c.x+192.0f ? 2u : 0u) |
           (p.y < c.y-48.0f ? 4u : 0u) | (p.y > c.y+48.0f ? 8u : 0u);
}
static inline unsigned marvel_group_near(MarvelGroupXY c, MarvelGroupXY p, unsigned far)
{
    return far | (p.x < c.x+144.0f ? 1u : 0u) | (p.x > c.x-144.0f ? 2u : 0u) |
           (p.y < c.y+48.0f ? 4u : 0u) | (p.y > c.y-48.0f ? 8u : 0u);
}
static inline bool marvel_group_choose(size_t n, size_t other, size_t far_other,
                                      unsigned prior, unsigned flag)
{
    return n && (n > other || (n == other && (prior & flag) && !far_other));
}
static inline bool marvel_follow_group_fold(MarvelGroupXY center_floor,
    const MarvelGroupXY *snapshot, size_t n, bool force_reset, MarvelGroupCarry *carry)
{
    if (!carry || (!snapshot && n) || n > INT32_MAX || !isfinite(center_floor.x) ||
        !isfinite(center_floor.y) || !isfinite(carry->target.x) ||
        !isfinite(carry->target.y) || (carry->direction & ~15u))
        return false;
    size_t fc[4] = {0}, nc[4] = {0};
    MarvelGroupXY lo = center_floor, hi = center_floor;
    for (size_t i = 0; i < n; ++i) {
        const MarvelGroupXY p = snapshot[i];
        if (!isfinite(p.x) || !isfinite(p.y)) return false;
        const unsigned f = marvel_group_far(center_floor, p);
        const unsigned j = marvel_group_near(center_floor, p, f);
        for (unsigned b = 0; b < 4; ++b) {
            if (f & (1u << b)) ++fc[b];
            if (j & (1u << b)) ++nc[b];
        }
        if (!i || p.x < lo.x) lo.x = p.x;
        if (!i || p.x > hi.x) hi.x = p.x;
        if (!i || p.y < lo.y) lo.y = p.y;
        if (!i || p.y > hi.y) hi.y = p.y;
    }
    if (n && fabsf(hi.x - lo.x) > 288.0f) fc[0] = fc[1] = nc[0] = nc[1] = 0;
    else if (n && fabsf(hi.y - lo.y) > 144.0f) fc[2] = fc[3] = nc[2] = nc[3] = 0;
    const unsigned d = force_reset ? 0u : carry->direction;
    const unsigned x = (marvel_group_choose(nc[0],nc[1],fc[1],d,1u) ? 1u : 0u) |
                       (marvel_group_choose(nc[1],nc[0],fc[0],d,2u) ? 2u : 0u);
    unsigned y = marvel_group_choose(nc[2],nc[3],fc[3],d,4u) ? 4u : 0u;
    if (marvel_group_choose(nc[3],nc[2],fc[2],d,8u)) y = 8u;
    lo = hi = center_floor;
    bool has_x = false, has_y = false;
    /* Repeat mask arithmetic on the immutable snapshots, never query owners again. */
    for (size_t i = 0; i < n; ++i) {
        const MarvelGroupXY p = snapshot[i];
        const unsigned m = marvel_group_near(center_floor, p, marvel_group_far(center_floor, p));
        if (m & x) {
            if (!has_x || p.x < lo.x) lo.x = p.x;
            if (!has_x || p.x > hi.x) hi.x = p.x;
            has_x = true;
        }
        if (m & y) {
            if (!has_y || p.y < lo.y) lo.y = p.y;
            if (!has_y || p.y > hi.y) hi.y = p.y;
            has_y = true;
        }
    }
    MarvelGroupCarry next = *carry;
    next.direction = x | y;
    if ((x && has_x) || force_reset) next.target.x = (hi.x+lo.x)/2.0f;
    if ((y && has_y) || force_reset) next.target.y = (hi.y+lo.y)/2.0f;
    if (!isfinite(next.target.x) || !isfinite(next.target.y)) return false;
    *carry = next;
    return true;
}
#endif
