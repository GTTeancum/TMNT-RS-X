#ifndef MARVEL_STOCK_COMBAT_BOXES_H
#define MARVEL_STOCK_COMBAT_BOXES_H
#include <stdbool.h>
#include <stdint.h>

typedef struct MarvelStockRect { int32_t x,y,width,height; } MarvelStockRect;
typedef struct MarvelStockDepth { float min,max; } MarvelStockDepth;

typedef struct MarvelStockBoxTransform {
    float animator_position_x,animator_position_y;
    float scale,rotation;
    bool flip_x,flip_y,absolute;
} MarvelStockBoxTransform;

/* Measured identity-scale and unrotated Animator2d path. For absolute
 * boxes supply the actual animator coordinates, not rendered sprite or
 * actor-int coordinates. Unsupported scale/angle fail closed. */
bool marvel_stock_box_transform(MarvelStockRect src,MarvelStockBoxTransform t,
                                MarvelStockRect *out);

/* ParisMath.IntersectHitboxes only. Real CollisionManager caller owns
 * active/tag/box-index checks, world-depth offset selection and hit result.
 * The vertical reference is actual world Y, not sprite Y or Z. */
bool marvel_stock_boxes_intersect(MarvelStockRect a,float a_world_y,MarvelStockDepth ad,
                                  MarvelStockRect b,float b_world_y,MarvelStockDepth bd);
#endif
