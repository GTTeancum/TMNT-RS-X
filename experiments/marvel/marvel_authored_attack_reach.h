#ifndef MARVEL_AUTHORED_ATTACK_REACH_H
#define MARVEL_AUTHORED_ATTACK_REACH_H
#include "character.h"
#include <limits.h>
#include <stddef.h>
#include <stdint.h>

typedef enum { MARVEL_REACH_UNBOUND, MARVEL_REACH_NONE, MARVEL_REACH_READ } MarvelReachRead;
typedef struct {
    bool override_enabled, add_projectile_reach;
    Rect override_value;
    size_t step_count; /* from verified complete ordered effective list */
    void *ctx;
    /* Exact live selected start, loop, recovery. Legitimate absent/empty
       returns NONE; unavailable virtual box/asset read returns UNBOUND. */
    MarvelReachRead (*phase)(void *, const Character *, const AttackStats *, unsigned, Rect *);
    /* NONE is actual typed backing reference null, not failed provider. */
    MarvelReachRead (*step)(void *, const AttackStats *, size_t, int32_t *, int32_t *);
} MarvelAuthoredReach;

static inline bool marvel_reach_add(Rect *r, Rect b)
{
    if (rectIsEmpty(b)) return true;
    if (rectIsEmpty(*r)) { *r = b; return true; }
    const int64_t ar = (int64_t)r->x + r->w, br = (int64_t)b.x + b.w;
    const int64_t ab = (int64_t)r->y + r->h, bb = (int64_t)b.y + b.h;
    if (ar < INT_MIN || ar > INT_MAX || br < INT_MIN || br > INT_MAX ||
        ab < INT_MIN || ab > INT_MAX || bb < INT_MIN || bb > INT_MAX)
        return false;
    const int64_t w = (ar > br ? ar : br) - (r->x < b.x ? r->x : b.x);
    const int64_t h = (ab > bb ? ab : bb) - (r->y < b.y ? r->y : b.y);
    if (w < INT_MIN || w > INT_MAX || h < INT_MIN || h > INT_MAX) return false;
    *r = rectUnion(*r, b);
    return true;
}

static inline bool marvel_authored_attack_reach(
    const Character *c, const AttackStats *a, const MarvelAuthoredReach *bound, Rect *out)
{
    Rect r = {0, 0, 0, 0};
    if (!out) return false;
    if (!a) { *out = r; return true; }
    if (!c || !bound) return false;
    if (bound->override_enabled) { *out = bound->override_value; return true; }
    if (!bound->phase) return false;
    for (unsigned i = 0; i < 3; ++i) {
        Rect b;
        const MarvelReachRead got = bound->phase(bound->ctx, c, a, i, &b);
        if (got == MARVEL_REACH_NONE) continue;
        if (got != MARVEL_REACH_READ || !marvel_reach_add(&r, b)) return false;
    }
    if (bound->add_projectile_reach) {
        if (bound->step_count && !bound->step) return false;
        for (size_t i = 0; i < bound->step_count; ++i) {
            int32_t reach, adjustment;
            const MarvelReachRead got = bound->step(bound->ctx, a, i, &reach, &adjustment);
            if (got == MARVEL_REACH_NONE) continue;
            if (got != MARVEL_REACH_READ) return false;
            const int64_t x = (int64_t)reach + adjustment;
            if (x < INT32_MIN || x > INT32_MAX || x < INT_MIN || x > INT_MAX ||
                !marvel_reach_add(&r, (Rect){(int)x, 0, 50, 20})) return false;
        }
    }
    *out = r;
    return true;
}
#endif
