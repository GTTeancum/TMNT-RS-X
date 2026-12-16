/* SPDX-License-Identifier: GPL-3.0-or-later
 * Offline-proof selector for unmodified gameplay. No input, clocks, renderer
 * behavior, files, or authored level identifiers. Plans are supplied separately.
 */
#ifndef TMNX_PASSIVE_ROLES_V2_H
#define TMNX_PASSIVE_ROLES_V2_H
#include <stdbool.h>
#include <stdint.h>

enum { TMN2_MAX_ROLES=4, TMN2_SCROLL=1, TMN2_BUSY=2 };
enum { TMN2_EXACT=0, TMN2_PRIVATE_ONE_CODE=1 };
enum { TMN2_SCROLL_STEPS=2, TMN2_MIN_X_Q8=32, TMN2_MAX_X_Q8=2048 };
#define TMN2_ANY UINT16_MAX

typedef struct {
    uint16_t gate, wave;
    uint8_t episode, kind, policy, minimum_enemies;
} Tmn2Role;

typedef struct {
    uint32_t render, loop_frame;
    int32_t view_x_q8;
    uint16_t gate, wave;
    uint8_t episode, room, enemies;
    bool gameplay, gated, may_scroll;
} Tmn2Point;

typedef struct {
    Tmn2Role roles[TMN2_MAX_ROLES];
    unsigned length, next, motion_steps;
    Tmn2Point previous;
    int32_t current_delta_q8;
    int direction;
    bool seen, blocked, prior_scroll;
} Tmn2Plan;

static inline bool tmn2_role_valid(const Tmn2Role *r)
{
    if (!r->episode || r->policy > TMN2_PRIVATE_ONE_CODE) return false;
    if (r->kind == TMN2_SCROLL)
        return r->policy == TMN2_EXACT && r->gate == TMN2_ANY &&
               r->wave == TMN2_ANY && r->minimum_enemies == 0;
    if (r->kind != TMN2_BUSY || r->minimum_enemies < 2) return false;
    /* The separate approval must name the bounded hard role. A wildcard can
       never widen an exceptional policy. Exact busy roles may use wildcards. */
    return r->policy == TMN2_EXACT ||
           (r->gate != TMN2_ANY && r->wave != TMN2_ANY);
}

/* Pass one point from the actual prerender site, including excluded sites.
 * A scroll means two consecutive, normal same-room horizontal render steps,
 * not a stationary camera, decorative character motion, scripted camera snap,
 * pause, shake, or transition. `may_scroll` belongs to the caller's engine gate.
 * Native loop numbers here are render counters, not time measurements.
 */
static inline unsigned tmn2_observe(Tmn2Plan *s,const Tmn2Point *x)
{
    if (!s || !x || s->blocked) return 0;
    if (!s->length || s->length > TMN2_MAX_ROLES) { s->blocked=true; return 0; }
    if (s->next >= s->length) return 0;
    if (!s->seen) {
        for (unsigned i=0;i<s->length;i++) if (!tmn2_role_valid(&s->roles[i])) {
            s->blocked=true;return 0;
        }
    }
    if (!x->render || (s->seen && x->render <= s->previous.render) ||
        (x->gameplay && (!x->loop_frame || !x->episode ||
                         (x->gated != (x->gate != TMN2_ANY)) ||
                         (!x->gated && x->wave != TMN2_ANY)))) {
        s->blocked=true;return 0;
    }
    const bool moving_view=x->gameplay && x->may_scroll && !x->gated && !x->enemies;
    const Tmn2Point *p=&s->previous;
    int32_t step=0;
    if (s->prior_scroll && moving_view && x->episode==p->episode && x->room==p->room &&
        (uint64_t)x->render==(uint64_t)p->render+1 &&
        (uint64_t)x->loop_frame==(uint64_t)p->loop_frame+1) {
        const int64_t delta=(int64_t)x->view_x_q8-p->view_x_q8;
        if ((delta>=TMN2_MIN_X_Q8 && delta<=TMN2_MAX_X_Q8) ||
            (delta<=-TMN2_MIN_X_Q8 && delta>=-TMN2_MAX_X_Q8)) step=(int32_t)delta;
    }
    if (!step) { s->motion_steps=0;s->direction=0; }
    else {
        const int d=step>0?1:-1;
        if (s->direction!=d) s->motion_steps=1;
        else if (s->motion_steps<TMN2_SCROLL_STEPS) ++s->motion_steps;
        s->direction=d;
    }
    s->current_delta_q8=step;s->prior_scroll=moving_view;s->previous=*x;s->seen=true;
    const Tmn2Role *r=&s->roles[s->next];
    if (!x->gameplay || r->episode!=x->episode) return 0;
    if (r->kind==TMN2_SCROLL) {
        if (!moving_view || s->motion_steps<TMN2_SCROLL_STEPS) return 0;
    } else if (!x->gated || x->wave==TMN2_ANY || x->enemies<r->minimum_enemies ||
               (r->gate!=TMN2_ANY && r->gate!=x->gate) ||
               (r->wave!=TMN2_ANY && r->wave!=x->wave)) return 0;
    return ++s->next;
}
#endif
