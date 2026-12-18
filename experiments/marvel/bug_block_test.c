#include "bug_block.h"

#include <assert.h>
#include <stdio.h>

struct Draw {
    double value;
    unsigned reactive, preventive;
};

static double next(void *p, enum MarvelBlockDrawSite site)
{
    struct Draw *d = p;
    if (site == MARVEL_BLOCK_DRAW_REACTIVE)
        ++d->reactive;
    else {
        assert(site == MARVEL_BLOCK_DRAW_PREVENTIVE);
        ++d->preventive;
    }
    return d->value;
}

int main(void)
{
    /* Private owned _020/_001 Block scalar recovery, not runtime defaults. */
    const struct MarvelBugBlockConfig cfg = {1.f, 1.f, .1f, .1f, 100.f};
    const struct MarvelShieldContact both[] = {
        {0, MARVEL_SHIELD_OTHER}, {1, MARVEL_SHIELD_FRONT}
    };
    const struct MarvelShieldContact extra[] = {
        {0, MARVEL_SHIELD_OTHER}, {-1, MARVEL_SHIELD_FRONT},
        {5, MARVEL_SHIELD_FRONT}, {6, MARVEL_SHIELD_OMNIDIRECTIONAL}
    };
    struct MarvelBugBlock s;
    struct Draw d = {.05, 0, 0};
    unsigned i;
    marvel_bug_block_reset(&s, &cfg);
    assert(s.preventive_remaining == 1.f && s.hold_remaining == 0.f);
    assert(!marvel_bug_block_react(&s,&cfg,MARVEL_BLOCK_OTHER,1,1,1,1,540,760,480,760,next,&d));
    assert(!marvel_bug_block_react(&s,&cfg,MARVEL_BLOCK_DEFENDING,1,1,1,1,540,760,480,760,next,&d));
    assert(!marvel_bug_block_react(&s,&cfg,MARVEL_BLOCK_IDLE,0,1,1,1,540,760,480,760,next,&d));
    assert(!marvel_bug_block_react(&s,&cfg,MARVEL_BLOCK_IDLE,1,0,1,1,540,760,480,760,next,&d));
    assert(!marvel_bug_block_react(&s,&cfg,MARVEL_BLOCK_IDLE,1,1,0,1,540,760,480,760,next,&d));
    assert(d.reactive == 0);
    assert(!marvel_bug_block_react(&s,&cfg,MARVEL_BLOCK_IDLE,1,1,1,0,540,760,480,760,next,&d));
    assert(!marvel_bug_block_react(&s,&cfg,MARVEL_BLOCK_IDLE,1,1,1,1,540,840,480,760,next,&d));
    assert(d.reactive == 2); /* both consumed a draw; 60/80/100 exact boundary */
    d.value = (double)cfg.incoming_chance;
    assert(!marvel_bug_block_react(&s,&cfg,MARVEL_BLOCK_ROAM,1,1,1,1,540,760,480,760,next,&d));
    d.value = .10;
    assert(marvel_bug_block_react(&s,&cfg,MARVEL_BLOCK_SEEKING,1,1,1,1,540,760,480,760,next,&d));
    assert(d.reactive == 4 && s.hold_remaining == 1.f && s.preventive_remaining == 1.f);
    assert(!marvel_bug_block_tick_hold(&s, .125f)); /* Block's .1s clip already finished. */
    for (i=0; i<6; ++i)
        assert(!marvel_bug_block_tick_hold(&s,.125f));
    assert(marvel_bug_block_tick_hold(&s,.125f));
    assert(marvel_bug_block_choose_shield(both,2,480,1,540,0) == 1);
    assert(marvel_bug_block_choose_shield(both,2,480,1,540,1) == -1);
    assert(marvel_bug_block_choose_shield(both,2,480,0,540,0) == -1);
    assert(marvel_bug_block_choose_shield(both,1,480,1,540,0) == -1);
    assert(marvel_bug_block_choose_shield(extra,4,480,1,540,0) == 5);
    assert(marvel_bug_block_choose_shield(extra,4,480,0,540,0) == 6);
    assert(marvel_bug_block_choose_shield(both,2,480,1,480,1) == 1);
    assert(marvel_bug_block_succeeds(1,1,1,0,0,0,0,0,0));
    assert(!marvel_bug_block_succeeds(0,1,1,0,0,0,0,0,0));
    assert(!marvel_bug_block_succeeds(1,0,1,0,0,0,0,0,0));
    assert(!marvel_bug_block_succeeds(1,1,0,0,0,0,0,0,0));
    assert(!marvel_bug_block_succeeds(1,1,1,1,0,0,0,0,0));
    assert(!marvel_bug_block_succeeds(1,1,1,0,1,0,0,0,0));
    assert(!marvel_bug_block_succeeds(1,1,1,0,0,1,0,0,0));
    assert(!marvel_bug_block_succeeds(1,1,1,0,0,0,1,0,0));
    assert(!marvel_bug_block_succeeds(1,1,1,0,0,0,0,1,0));
    assert(!marvel_bug_block_succeeds(1,1,1,0,0,0,0,0,1));
    marvel_bug_block_after_fsm(&s,1,.25f);
    assert(s.preventive_remaining == 1.f);
    marvel_bug_block_after_fsm(&s,0,.25f); /* no late Idle path */
    assert(s.preventive_remaining == .75f);
    assert(!marvel_bug_block_idle(&s,&cfg,1,1,.25f,next,&d));
    assert(s.preventive_remaining == .5f && d.preventive == 0);
    marvel_bug_block_after_fsm(&s,0,.25f);
    assert(s.preventive_remaining == .25f);
    d.value = (double)cfg.preventive_chance;
    assert(!marvel_bug_block_idle(&s,&cfg,1,1,.25f,next,&d));
    assert(s.preventive_remaining == 1.f && d.preventive == 1);
    marvel_bug_block_after_fsm(&s,0,.25f);
    assert(s.preventive_remaining == .75f);
    assert(!marvel_bug_block_idle(&s,&cfg,1,0,.75f,next,&d));
    assert(s.preventive_remaining == .75f && d.preventive == 1);
    assert(!marvel_bug_block_idle(&s,&cfg,0,1,.75f,next,&d));
    assert(s.preventive_remaining == 1.f && d.preventive == 1);
    d.value = .05;
    assert(marvel_bug_block_idle(&s,&cfg,1,1,1.f,next,&d));
    assert(s.hold_remaining == 1.f && s.preventive_remaining == 1.f && d.preventive == 2);
    puts("PASS: Bug ordinary Block draw sites, double-decay clock, exact chance/range boundaries, hold exit and shield receipt");
    return 0;
}
