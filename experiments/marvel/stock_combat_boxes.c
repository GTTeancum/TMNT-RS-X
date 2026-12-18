#include "stock_combat_boxes.h"
#include <limits.h>
#include <math.h>

static bool int_coord(float x)
{
    return isfinite(x) && (double)x>=(double)INT32_MIN && (double)x<=(double)INT32_MAX;
}

bool marvel_stock_box_transform(MarvelStockRect r,MarvelStockBoxTransform t,
                                MarvelStockRect *out)
{
    if (!out) return false;
    /* The original starts with Width <= 0 and returns the original rectangle. */
    if (r.width<=0) {
        *out=r;
        return true;
    }
    if (t.scale!=1.0f || t.rotation!=0.0f)
        return false;
    int64_t x=r.x,y=r.y;
    if (t.flip_x) x=-(int64_t)r.width-x;
    if (t.flip_y) y=-(int64_t)r.height-y;
    if (t.absolute) {
        if (!int_coord(t.animator_position_x) || !int_coord(t.animator_position_y))
            return false;
        /* Each animator anchor is truncated separately from local extents. */
        x+=(int32_t)t.animator_position_x;
        y+=(int32_t)t.animator_position_y;
    }
    if (x<INT32_MIN || x>INT32_MAX || y<INT32_MIN || y>INT32_MAX)
        return false;
    *out=(MarvelStockRect){(int32_t)x,(int32_t)y,r.width,r.height};
    return true;
}

bool marvel_stock_boxes_intersect(MarvelStockRect a,float ay,MarvelStockDepth ad,
                                  MarvelStockRect b,float by,MarvelStockDepth bd)
{
    if (a.x>=(int64_t)b.x+b.width || b.x>=(int64_t)a.x+a.width)
        return false;
    const float at=ay-(float)a.y,bt=by-(float)b.y;
    return at>bt-(float)b.height && bt>at-(float)a.height &&
           bd.min<ad.max && ad.min<bd.max;
}
