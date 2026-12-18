#ifndef MARVEL_STOCK_TERRAIN_CONTACTS_H
#define MARVEL_STOCK_TERRAIN_CONTACTS_H
#include "cooked_height_bind.h"
#include "solo_body_contact.h"

typedef struct MarvelStockTerrainXY { float x,y; } MarvelStockTerrainXY;

/* Rect is actual source body footprint (for PostTick it is Inflate(-1,-1)).
 * Each query retains the full typed HeightmapInfo chosen by strict >. */
bool marvel_stock_find_floor_3d(const MarvelCookedHeightBinding *,MarvelRingRect,float x,float y,
                                MarvelCookedHeight *);
bool marvel_stock_rigid_post_terrain3d(MarvelSoloBody *,const MarvelCookedHeightBinding *);
bool marvel_stock_terrain_axis_admits(const MarvelCookedHeightBinding *,bool ignore_walls,
                                      int column,int row,float prior_z,unsigned axis,float step,
                                      bool *result);
/* Exact Tile.GetIntersectionDepth: typed raw MaskWithFlip plus optional
 * source height flags replace only the diagonal bits for X movement. */
bool marvel_stock_tile_depth(MarvelStockTerrainXY position,MarvelRingRect body,
                             MarvelStockTerrainXY delta,MarvelRingRect tile,
                             uint32_t raw_mask_with_flip,const MarvelCookedHeight *selected_height,
                             MarvelStockTerrainXY *depth);
#endif
