/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_FRAME_TRACE_H
#define TMNX_FRAME_TRACE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    TMNX_FT_CAPACITY = 1024,
    TMNX_FT_VERSION = 2,
    TMNX_FT_OFF = 0,
    TMNX_FT_RECORDING = 1,
    TMNX_FT_FROZEN = 2,
    TMNX_FT_NO_CLOCK = 3,
    TMNX_FT_FREEZE_PAUSE = 1,
    TMNX_FT_FREEZE_STAGE_EXIT = 2,

    TMNX_FT_STEADY_PLAY = 1u << 0, /* original unhalted play, not cutscene/freeze/transition */
    TMNX_FT_CAMERA_BLOCK = 1u << 1, /* actual camera context, not an enemy-count or fight verdict */
    TMNX_FT_CUTSCENE = 1u << 2,
    TMNX_FT_SCENE_FREEZE = 1u << 3,
    TMNX_FT_CONTEXT_SKIP = 1u << 4,
    TMNX_FT_ROOM_CHANGED = 1u << 5,
    TMNX_FT_SONG_NAMED = 1u << 6, /* logical song name; not endpoint audio */
    TMNX_FT_REAL_SCENE_TICK = 1u << 7,
    TMNX_FT_NO_SINGLE_PRESENT = 1u << 8,
    TMNX_FT_CLOCK_INVALID = 1u << 9,
    TMNX_FT_LOAD_AT_LOOP_BEGIN = 1u << 10
};
#define TMNX_FT_MISSING UINT32_MAX

/* These definitions are also the debugger-only, frozen, little-endian wire
 * layout. No live C reader may look at the ring or its writer-owned header. */
typedef struct {
    uint32_t magic, version, headerBytes, rowBytes;
    uint32_t capacity, profile, state, count;
    uint64_t counterHz, totalRows;
    uint32_t next, freezeReason;
} TmnxFrameTraceHeader;

typedef struct {
    uint64_t updateStart;
    uint32_t updateWall, drawOtherWall, rasterLoopWall, presentWall, paceWall, tailWall;
    uint32_t mixedFramesBefore, mixedFramesAfter, flags;
    uint16_t stage, roomBefore, roomDraw, actors;
    uint8_t activeHeroIds, activeHeroCount, controlHeroIds, activeHeroSeats;
    uint8_t rosterSeats, attachedPadSeats, hudState, reserved;
    uint32_t drawTotalWall;
    uint32_t iteration, deliberateWaitWall;
    uint16_t arenaId, waveIndex, collisionTargets;
    uint8_t waveState, waveContent;
} TmnxFrameTraceRow;

typedef struct {
    TmnxFrameTraceHeader header;
    TmnxFrameTraceRow rows[TMNX_FT_CAPACITY];
} TmnxFrameTraceDump;

typedef struct {
    uint64_t counter;
    uint32_t mixedFrames, iteration;
    uint16_t room;
    bool accepted, loadedThisIteration;
} TmnxFrameTraceUpdate;
typedef struct {
    uint32_t flags;
    uint16_t stage, room;
    uint16_t arenaId, waveIndex, collisionTargets;
    uint8_t waveState, waveContent;
    uint8_t activeHeroIds, activeHeroCount, controlHeroIds, activeHeroSeats;
    uint8_t rosterSeats, attachedPadSeats, hudState;
} TmnxFrameTraceContext;

extern TmnxFrameTraceDump tmnxFrameTraceCapture; /* debugger symbol, read only when FROZEN */
const TmnxFrameTraceDump* tmnxFrameTraceReadFrozen(void);

void tmnxFrameTraceInit(uint64_t counterHz);
TmnxFrameTraceUpdate tmnxFrameTraceStartUpdate(unsigned room, uint32_t iteration, bool loadedThisIteration);
void tmnxFrameTraceStartDraw(const TmnxFrameTraceUpdate*, const TmnxFrameTraceContext*,
                             uint64_t drawStart);
void tmnxFrameTraceEndDraw(int actors);
void tmnxFrameTraceFreeze(unsigned reason);
bool tmnxFrameTraceInDraw(void);
uint64_t tmnxFrameTraceCounter(void);
uint64_t tmnxFrameTraceGameTick(uint64_t* raw);
void tmnxFrameTraceRaster(uint64_t begin, uint64_t end);
void tmnxFrameTracePresentStart(void);
void tmnxFrameTracePaceStart(void);
void tmnxFrameTracePaceEnd(void);
void tmnxFrameTraceWaitLoop(uint64_t begin, uint64_t end);
uint8_t tmnxFrameTraceAttachedPads(void);

/* Only the existing audio callback publishes the existing mixer progress.
 * This snapshot needs no SDL device lock and mutates no mixing state. */
uint32_t tmnxFrameTraceMixedFrames(void);

_Static_assert(sizeof(TmnxFrameTraceHeader) == 56, "frozen trace header layout");
_Static_assert(offsetof(TmnxFrameTraceHeader, state) == 24, "frozen flag offset");
_Static_assert(sizeof(TmnxFrameTraceRow) == 80, "frozen trace row layout");
_Static_assert(offsetof(TmnxFrameTraceDump, rows) == 56, "frozen trace row start");
_Static_assert(sizeof(TmnxFrameTraceDump) == 56u + 80u * TMNX_FT_CAPACITY, "frozen extent");
#endif
