#ifndef MARVEL_STOCK_STAGE01_TERRAIN_SWEEP_H
#define MARVEL_STOCK_STAGE01_TERRAIN_SWEEP_H
#include "stock_terrain_contacts.h"
#include "stock_displacement.h"

typedef struct MarvelStockTerrainSweepOps {
    void *actor;
    bool (*publish_owner_position_if_same_body)(void *,const MarvelSoloBody *);
    bool (*read_freeze_tile_speed_modifiers)(void *);
    bool owner_can_treat_pit_like_floor;
} MarvelStockTerrainSweepOps;

/* DoPlayfieldCollision3D for the actual owned Stage01 tileset mask subset;
 * its typed per-cell map and full HeightmapInfo are used, not a stripe.
 * Calls are local-authoritative and run twice in CollisionManager order. */
bool marvel_stock_stage01_sweep(MarvelSoloBody *,MarvelStockDisplacement *,
                                 const MarvelCookedHeightBinding *,const MarvelStockTerrainSweepOps *);
#endif
