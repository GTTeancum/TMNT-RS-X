/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_IGR_LATCH_H
#define TMNX_IGR_LATCH_H

#include <stdbool.h>
#include <stdint.h>

enum { TMNX_IGR_SLOTS = 4, TMNX_IGR_TRIGGER = 7680 };

typedef struct {
    int32_t instance;
    bool armed;
    bool attached;
} TmnxIgrPad;

typedef struct {
    TmnxIgrPad pads[TMNX_IGR_SLOTS];
    unsigned requestedSeat; /* One-based; zero means no request this title. */
} TmnxIgrLatch;

/* An actual detach invalidates its edge even if the backend later reuses an
 * instance ID; the first observed full chord after attach is not an edge. */
static inline void tmnxIgrDetach(TmnxIgrLatch *state, unsigned seat)
{
    if (seat < TMNX_IGR_SLOTS)
        state->pads[seat] = (TmnxIgrPad){0};
}

/* All four controls belong to this one raw device snapshot. This path is
 * independent of the game's held/down input and remappable controller layer. */
static inline bool tmnxIgrObserve(TmnxIgrLatch *state, unsigned seat, int32_t instance,
                                  int left, int right, bool back, bool black)
{
    if (state->requestedSeat || seat >= TMNX_IGR_SLOTS)
        return false;
    if (instance < 0) {
        tmnxIgrDetach(state, seat);
        return false;
    }
    TmnxIgrPad *pad = state->pads + seat;
    if (!pad->attached || pad->instance != instance)
        *pad = (TmnxIgrPad){.instance = instance, .attached = true};
    const bool complete = left > TMNX_IGR_TRIGGER && right > TMNX_IGR_TRIGGER &&
                          back && black;
    if (!complete) {
        pad->armed = true;
        return false;
    }
    if (!pad->armed)
        return false;
    state->requestedSeat = seat + 1;
    return true;
}

#endif
