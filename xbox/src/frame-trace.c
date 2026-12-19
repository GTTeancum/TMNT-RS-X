/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "tmnx-frame-trace.h"

#ifndef TMNX_TRACE_PROFILE
#error Trace build must identify the exact performance control profile.
#endif

/* Linker/debugger finds the one contiguous, frozen object by symbol. No
 * mutable pointers, system records, title filesystem access or live reader. */
TmnxFrameTraceDump tmnxFrameTraceCapture;
#define HDR (tmnxFrameTraceCapture.header)
static struct {
    TmnxFrameTraceRow row;
    uint64_t drawStart, presentStart, paceStart, paceEnd, raster, lastRasterEnd;
    uint64_t waitStart, waitEnd;
    unsigned presents;
    bool active, paceBegan, paceEnded, waitEntered, invalid;
} pending;

_Static_assert((TMNX_FT_CAPACITY & (TMNX_FT_CAPACITY-1)) == 0, "ring indexing");
_Static_assert(sizeof(tmnxFrameTraceCapture) + sizeof(pending) < 96u*1024u,
               "stock Xbox trace budget");
_Static_assert(__atomic_always_lock_free(sizeof(uint32_t), 0), "native trace publication");

static uint32_t state(void)
{
    return __atomic_load_n(&HDR.state, __ATOMIC_ACQUIRE);
}

void tmnxFrameTraceInit(uint64_t hz)
{
    if (state() != TMNX_FT_OFF) return;
    HDR.magic = UINT32_C(0x54464d54); /* ASCII TMFT */
    HDR.version = TMNX_FT_VERSION;
    HDR.headerBytes = sizeof(HDR);
    HDR.rowBytes = sizeof(TmnxFrameTraceRow);
    HDR.capacity = TMNX_FT_CAPACITY;
    HDR.profile = TMNX_TRACE_PROFILE;
    HDR.counterHz = hz;
    __atomic_store_n(&HDR.state, hz ? TMNX_FT_RECORDING : TMNX_FT_NO_CLOCK, __ATOMIC_RELEASE);
}

const TmnxFrameTraceDump* tmnxFrameTraceReadFrozen(void)
{
    /* The main writer never touches the capture again after this publication.
       Only a console reset/new title instance can make another capture. */
    return state() == TMNX_FT_FROZEN ? &tmnxFrameTraceCapture : NULL;
}

void tmnxFrameTraceFreeze(unsigned reason)
{
    if (pending.active || state() != TMNX_FT_RECORDING || !HDR.count) return;
    HDR.freezeReason = reason;
    __atomic_store_n(&HDR.state, TMNX_FT_FROZEN, __ATOMIC_RELEASE);
}

TmnxFrameTraceUpdate tmnxFrameTraceStartUpdate(unsigned room, uint32_t iteration, bool loadedThisIteration)
{
    if (state() != TMNX_FT_RECORDING || pending.active) return (TmnxFrameTraceUpdate){0};
    TmnxFrameTraceUpdate out;
    out.mixedFrames = tmnxFrameTraceMixedFrames();
    out.counter = tmnxFrameTraceCounter();
    out.room = room <= UINT16_MAX ? (uint16_t)room : 0;
    out.accepted = true;
    out.iteration = iteration;
    out.loadedThisIteration = loadedThisIteration;
    return out;
}

void tmnxFrameTraceStartDraw(const TmnxFrameTraceUpdate* update, const TmnxFrameTraceContext* context,
                             uint64_t drawStart)
{
    if (!update->accepted || pending.active || state() != TMNX_FT_RECORDING) return;
    pending.row = (TmnxFrameTraceRow){
        .updateStart = update->counter, .mixedFramesBefore = update->mixedFrames,
        .iteration = update->iteration, .arenaId = context->arenaId, .waveIndex = context->waveIndex,
        .collisionTargets = context->collisionTargets, .waveState = context->waveState,
        .waveContent = context->waveContent,
        .flags = context->flags, .stage = context->stage, .roomBefore = update->room,
        .roomDraw = context->room, .activeHeroIds = context->activeHeroIds,
        .activeHeroCount = context->activeHeroCount, .controlHeroIds = context->controlHeroIds,
        .activeHeroSeats = context->activeHeroSeats, .rosterSeats = context->rosterSeats,
        .attachedPadSeats = context->attachedPadSeats, .hudState = context->hudState
    };
    pending.drawStart = drawStart;
    pending.raster = 0;
    pending.lastRasterEnd = drawStart;
    pending.presents = 0;
    pending.paceBegan = pending.paceEnded = pending.waitEntered = pending.invalid = false;
    pending.active = true;
}

bool tmnxFrameTraceInDraw(void) { return pending.active; }

static uint32_t duration(uint64_t begin, uint64_t end)
{
    if (end < begin || end - begin >= TMNX_FT_MISSING) {
        pending.invalid = true;
        return TMNX_FT_MISSING;
    }
    return (uint32_t)(end-begin);
}

void tmnxFrameTraceRaster(uint64_t begin, uint64_t end)
{
    /* Main-thread C2D flush paint loop. Late/overlapping samples cannot be
       subtracted from pre-present work and intentionally invalidate the row. */
    if (!pending.active) return;
    const uint32_t d = duration(begin, end);
    if (d == TMNX_FT_MISSING || begin < pending.lastRasterEnd || pending.presents ||
        pending.raster + d >= TMNX_FT_MISSING) {
        pending.invalid = true;
        return;
    }
    pending.raster += d;
    pending.lastRasterEnd = end;
}

void tmnxFrameTracePresentStart(void)
{
    if (!pending.active) return;
    if (pending.presents == 0) pending.presentStart = tmnxFrameTraceCounter();
    if (pending.presents < 2) ++pending.presents;
}

void tmnxFrameTracePaceStart(void)
{
    if (!pending.active || pending.presents != 1 || pending.paceBegan) return;
    pending.paceStart = tmnxFrameTraceCounter();
    pending.paceBegan = true;
}

void tmnxFrameTracePaceEnd(void)
{
    if (!pending.active || pending.presents != 1 || !pending.paceBegan || pending.paceEnded) return;
    pending.paceEnd = tmnxFrameTraceCounter();
    pending.paceEnded = true;
}

/* Only the intentionally entered software pace loop through its deadline,
 * not deadline setup, no-wait paths or an after-deadline wake-up. */
void tmnxFrameTraceWaitLoop(uint64_t begin, uint64_t end)
{
    if (!pending.active || pending.presents != 1 || !pending.paceBegan || pending.paceEnded) return;
    if (pending.waitEntered) {
        pending.invalid = true;
        return;
    }
    pending.waitStart = begin;
    pending.waitEnd = end;
    pending.waitEntered = true;
}

void tmnxFrameTraceEndDraw(int actors)
{
    if (!pending.active) return;
    const uint64_t end = tmnxFrameTraceCounter();
    pending.active = false;

    TmnxFrameTraceRow* r = &pending.row;
    r->actors = actors >= 0 && actors < UINT16_MAX ? (uint16_t)actors : UINT16_MAX;
    r->mixedFramesAfter = tmnxFrameTraceMixedFrames();
    r->updateWall = duration(r->updateStart, pending.drawStart);
    r->drawTotalWall = duration(pending.drawStart, end);
    r->drawOtherWall = r->presentWall = r->paceWall = r->tailWall = TMNX_FT_MISSING;
    r->deliberateWaitWall = TMNX_FT_MISSING;
    r->rasterLoopWall = (uint32_t)pending.raster;
    if (pending.presents != 1 || !pending.paceBegan || !pending.paceEnded) {
        r->flags |= TMNX_FT_NO_SINGLE_PRESENT;
    } else {
        const uint32_t beforePresent = duration(pending.drawStart, pending.presentStart);
        r->presentWall = duration(pending.presentStart, pending.paceStart);
        r->paceWall = duration(pending.paceStart, pending.paceEnd);
        r->tailWall = duration(pending.paceEnd, end);
        if (!pending.waitEntered) {
            r->deliberateWaitWall = 0;
        } else if (pending.waitStart < pending.paceStart || pending.waitEnd > pending.paceEnd) {
            pending.invalid = true;
        } else {
            r->deliberateWaitWall = duration(pending.waitStart, pending.waitEnd);
        }
        if (beforePresent != TMNX_FT_MISSING && pending.lastRasterEnd <= pending.presentStart &&
            pending.raster <= beforePresent)
            r->drawOtherWall = beforePresent - (uint32_t)pending.raster;
        else
            pending.invalid = true;
    }
    if (pending.invalid) r->flags |= TMNX_FT_CLOCK_INVALID;

    /* Only this main thread ever writes a row or these indices. Freeze
       publishes the entire fixed buffer after the last complete record. */
    tmnxFrameTraceCapture.rows[HDR.next] = *r;
    HDR.next = (HDR.next + 1u) & (TMNX_FT_CAPACITY - 1u);
    if (HDR.count < TMNX_FT_CAPACITY) ++HDR.count;
    ++HDR.totalRows;
}
