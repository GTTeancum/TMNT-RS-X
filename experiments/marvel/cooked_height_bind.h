#ifndef MARVEL_COOKED_HEIGHT_BIND_H
#define MARVEL_COOKED_HEIGHT_BIND_H
#include "cooked_playfield_read.h"
#include "solo_combat_ring.h"

typedef struct MarvelCookedHeightBinding {
    const MarvelCookedTileLayer *collision;
    const MarvelCookedHeight *rows;
    size_t count;
} MarvelCookedHeightBinding;

/* Real typed map: retain source masks and the source no-floor sentinel.
 * A missing map is false, not a successful sentinel or flat floor. */
static inline bool marvel_cooked_ring_read_height(void *context,float x,float y,MarvelRingTile *out)
{
    const MarvelCookedHeightBinding *b=context;
    MarvelCookedHeight h;
    if (!b||!out||!marvel_cooked_get_height(b->collision,b->rows,b->count,x,y,&h)) return false;
    *out=(MarvelRingTile){(float)h.height,h.flag};
    return true;
}
#endif
