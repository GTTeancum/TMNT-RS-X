// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TMNX_CPU_PRESENT_CLOCK_H
#define TMNX_CPU_PRESENT_CLOCK_H
#include <stdbool.h>
#include <stdint.h>

/* In-process metadata only. A single main thread writes; not a concurrent
   or externally live read interface. No frame pixels, audio, input or file I/O. */
enum { TMNX_PC_CAP = 1024 };
enum {
    TMNX_PC_ANCHOR = 1u << 0,       /* no previous successful CPU publish */
    TMNX_PC_STANDALONE = 1u << 1,   /* original pace call without a publish */
    TMNX_PC_RESET = 1u << 2,        /* original scheduler resynchronized */
    TMNX_PC_LATE = 1u << 3,         /* original late path did not wait */
    TMNX_PC_CLOCK = 1u << 4,        /* unusable clock/order; sticky */
    TMNX_PC_RANGE = 1u << 5         /* interval segmentation overflow */
};
typedef struct {
    uint64_t ordinal, cpu_publish_qpc;
    uint32_t after_copy_ticks, standalone_ticks, overshoot_ticks;
    uint16_t wait_calls, flags;
} TmnxPcRow;
typedef struct {
    uint64_t qpc_hz, latest_ordinal;
    TmnxPcRow rows[TMNX_PC_CAP];
} TmnxPcBuffer;
typedef struct {
    uint64_t ordinal, previous, seen_until;
    uint32_t after_copy, standalone, overshoot;
    uint16_t calls, flags;
    bool observed, bad_clock;
} TmnxPcCursor;
_Static_assert((TMNX_PC_CAP & (TMNX_PC_CAP - 1)) == 0, "ring capacity");
_Static_assert(sizeof(TmnxPcRow) == 32 && sizeof(TmnxPcBuffer) == 32784, "fixed meter size");

static inline void tmnxPcAdd(TmnxPcCursor *s, uint32_t *sum, uint64_t n)
{
    if (n > UINT32_MAX - *sum) s->flags |= TMNX_PC_RANGE;
    else *sum += (uint32_t)n;
}
static inline void tmnxPcPublish(TmnxPcCursor *s, volatile TmnxPcBuffer *b, uint64_t entry)
{
    if (s->ordinal == UINT64_MAX) { s->bad_clock = true; return; }
    if (s->ordinal) {
        if (entry <= s->previous ||
            (uint64_t)s->after_copy + s->standalone + s->overshoot > entry - s->previous)
            s->bad_clock = true;
    } else {
        s->flags |= TMNX_PC_ANCHOR;
    }
    uint16_t flags = s->flags | (s->bad_clock ? TMNX_PC_CLOCK : 0);
    const bool usable = !(flags & (TMNX_PC_CLOCK | TMNX_PC_RANGE));
    volatile TmnxPcRow *row = &b->rows[s->ordinal & (TMNX_PC_CAP - 1)];
    /* Only inspect quiescent memory. Volatile preserves observations even
       though no consumer, callback or externally accessible API is linked. */
    row->cpu_publish_qpc = entry;
    row->after_copy_ticks = usable ? s->after_copy : 0;
    row->standalone_ticks = usable ? s->standalone : 0;
    row->overshoot_ticks = usable ? s->overshoot : 0;
    row->wait_calls = usable ? s->calls : 0;
    row->flags = flags;
    row->ordinal = ++s->ordinal;
    b->latest_ordinal = s->ordinal;
    s->previous = entry;
    s->after_copy = s->standalone = s->overshoot = 0;
    s->calls = s->flags = 0;
}

/* All points are from the existing SDL/QPC reads in one original pacing
   call. CPU publish follows the blit/SFENCE, not an independent CRTC latch.
   Account for its wait after publishing the preceding interval. */
static inline void tmnxPcPace(TmnxPcCursor *s, volatile TmnxPcBuffer *b,
                             uint64_t hz, bool after_copy,
                             uint64_t entry, uint64_t first, uint64_t deadline,
                             uint64_t observed_end, bool delayed, unsigned status)
{
    if (hz <= 1000 || (b->qpc_hz != 0 && b->qpc_hz != hz) ||
        (s->observed && entry < s->seen_until) || first < entry || observed_end < first ||
        (delayed && (first >= deadline || observed_end < deadline || (status & TMNX_PC_LATE))) ||
        (!delayed && (observed_end != first || (first < deadline && !(status & TMNX_PC_LATE)))))
        s->bad_clock = true;
    if (b->qpc_hz == 0 && hz > 1000) b->qpc_hz = hz;

    if (after_copy) tmnxPcPublish(s, b, entry);
    s->seen_until = observed_end;
    s->observed = true;
    if (s->ordinal == 0) return; /* do not charge waits before the first publish */

    s->flags |= status | (after_copy ? 0 : TMNX_PC_STANDALONE);
    if (!delayed || s->bad_clock) return;
    tmnxPcAdd(s, after_copy ? &s->after_copy : &s->standalone, deadline - first);
    /* Scheduler overshoot is charged to the frame, never deducted as pace. */
    tmnxPcAdd(s, &s->overshoot, observed_end - deadline);
    if (s->calls == UINT16_MAX) s->flags |= TMNX_PC_RANGE;
    else ++s->calls;
}
#endif
