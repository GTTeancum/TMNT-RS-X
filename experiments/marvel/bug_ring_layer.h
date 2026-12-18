#ifndef MARVEL_BUG_RING_LAYER_H
#define MARVEL_BUG_RING_LAYER_H
#include "game_rng.h"

enum {
    MARVEL_RING_CLOSE=1, MARVEL_RING_MEDIUM=2, MARVEL_RING_FAR=4
};

typedef struct MarvelRingOffsets {
    float close,medium,far; /* Source GameSettings values. */
} MarvelRingOffsets;

/* Opening three entries are melee. GetAttackReach must supply the real first
 * attack frame-box reach used by Setup, not a substitute hurt/contact box. */
bool marvel_bug_ring_melee_layers(int32_t reach_x,int32_t reach_width,
                                  MarvelRingOffsets source,unsigned *layers);

/* Input bits are the live left/right slot IsBlockedFor outcomes for this
 * exact actor, not whether its proposed position appears visually occupied.
 * Choosing a layer does not reserve either slot. */
bool marvel_bug_ring_select(MarvelGameRng *rng,unsigned available,
                            unsigned left_blocked,unsigned right_blocked,
                            unsigned *layer);
#endif
