/* Native-only playback pacing and witness/readback comparator. */
#ifndef MARVEL_OPENING_TAPE_PROBE_H
#define MARVEL_OPENING_TAPE_PROBE_H
#define OPENING_TAPE_READ_ONLY
#include "opening_tape.h"

typedef struct OpeningTapeClock {
    uint32_t last_ms;
    unsigned credit; /* 1000 units per fixed step; 60 units per real ms. */
} OpeningTapeClock;

static OpeningTapeClock opening_probe_clock_start(uint32_t now)
{
    return (OpeningTapeClock){now,1000}; /* First recorded sample is immediate. */
}

static bool opening_probe_clock_next(OpeningTapeClock *c,uint32_t now)
{
    const uint32_t elapsed=now-c->last_ms;  /* Win32 modulo-32-bit rollover */
    c->last_ms=now;
    c->credit+=(unsigned)(elapsed>50?50:elapsed)*60;
    if(c->credit>3000) c->credit=3000;      /* discard excess wall-time debt only */
    if(c->credit<1000) return false;
    c->credit-=1000;
    return true;
}

typedef enum OpeningProbeStatus {
    OPENING_PROBE_MORE, OPENING_PROBE_PASS, OPENING_PROBE_MISMATCH,
    OPENING_PROBE_BAD_WITNESS_ORDER, OPENING_PROBE_BAD_CAMERA_ORDER,
    OPENING_PROBE_TOO_SHORT, OPENING_PROBE_TOO_LONG
} OpeningProbeStatus;

typedef struct OpeningTapeProbe {
    uint32_t next, done_tick;
    uint64_t actual_witness, actual_pixels;
} OpeningTapeProbe;

/* This hash reads actual numeric ARGB32 words from the supplied memory.
 * Volatile preserves real framebuffer-memory loads after the write/flush;
 * this alone cannot certify physical wire/scanout, display, or timing. */
static uint64_t opening_probe_framebuffer(const volatile uint32_t *fb)
{
    enum { X=(OPENING_XBOX_W-OPENING_PAINT_W)/2, Y=(OPENING_XBOX_H-OPENING_PAINT_H)/2 };
    uint64_t hash=UINT64_C(14695981039346656037);
    for(unsigned y=0;y<OPENING_PAINT_H;++y)
        for(unsigned x=0;x<OPENING_PAINT_W;++x) {
            hash^=fb[(y+Y)*OPENING_XBOX_W+x+X];
            hash*=UINT64_C(1099511628211);
        }
    return hash;
}

static OpeningProbeStatus opening_probe_compare(OpeningTapeProbe *p,const OpeningTape *t,
                                                  const OpeningWitness *w,uint64_t pixels)
{
    if(p->next>=t->count) return OPENING_PROBE_TOO_SHORT;
    const OpeningTapeFrame *expected=&t->frame[p->next];
    p->actual_witness=opening_tape_witness(w);
    p->actual_pixels=pixels;
    if(w->tick!=p->next+1) return OPENING_PROBE_BAD_WITNESS_ORDER;
    if(p->actual_witness!=expected->witness||pixels!=expected->pixels)
        return OPENING_PROBE_MISMATCH;
    if(w->transitions&OPENING_BLOCK_DONE) {
        if(p->done_tick||!w->camera_block_owned||w->camera_released||
           w->row!=OPENING_ROW_DONE||w->blocker_count)
            return OPENING_PROBE_BAD_CAMERA_ORDER;
        p->done_tick=w->tick;
    }
    if(w->camera_released||(w->transitions&OPENING_CAMERA_RELEASED)) {
        if(!p->done_tick||p->done_tick>=w->tick||w->camera_block_owned||
           !w->camera_released||!(w->transitions&OPENING_CAMERA_RELEASED)||
           w->row!=OPENING_ROW_DONE||!w->player_hp||w->blocker_count)
            return OPENING_PROBE_BAD_CAMERA_ORDER;
        if(p->next+1!=t->count) return OPENING_PROBE_TOO_LONG;
        ++p->next;
        return OPENING_PROBE_PASS;
    }
    if(p->next+1>=t->count) return OPENING_PROBE_TOO_SHORT;
    ++p->next;
    return OPENING_PROBE_MORE;
}
#endif
