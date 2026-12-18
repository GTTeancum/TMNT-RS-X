#ifndef MARVEL_RING_FLAT_HEIGHT_H
#define MARVEL_RING_FLAT_HEIGHT_H
#include "solo_combat_ring.h"
/* Output of verified raw full-column classification, not a physics bitmap. */
typedef struct MarvelRingFlatHeight {
    unsigned layer_columns,layer_rows,tile_scale;
    unsigned first_columns_inclusive,last_columns_inclusive,first_bottom_floor_row;
} MarvelRingFlatHeight;
/* The only supported profile is an unbroken top-reaching wall and a flat
 * floor from first_bottom_floor_row to the bottom, same in every supplied
 * column. Owner archive recovery must prove that before creating the view. */
bool marvel_ring_read_flat_height(void *,float x,float y,MarvelRingTile *);
#endif
