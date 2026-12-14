/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_CACHE_TRIM_H
#define TMNX_CACHE_TRIM_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct { unsigned room, evictions; } TmxTrimResult;
/* Pure bounded control: only real measured room authorizes success; an
   allocation may be contended/fragmented even if the page count passes. */
static inline TmxTrimResult tmxTrimTo(unsigned floor, unsigned limit,
                       unsigned (*room)(void*), bool (*drop)(void*), void *ctx)
{
    TmxTrimResult r={room(ctx),0};
    while(r.room && r.room<floor && r.evictions<limit && drop(ctx)){
        ++r.evictions;
        r.room=room(ctx);
    }
    return r;
}
#endif
