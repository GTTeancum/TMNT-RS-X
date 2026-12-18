#include "ring_flat_height.h"
#include <math.h>

bool marvel_ring_read_flat_height(void *opaque,float x,float y,MarvelRingTile *out)
{
    const MarvelRingFlatHeight *g=opaque;
    int row,col,scale,nrow,ncol,total_height;
    if (!g || !out || !g->layer_columns || g->layer_columns>32767 ||
        g->layer_rows<2 || g->layer_rows>32767 || !g->tile_scale || g->tile_scale>32767 ||
        g->first_columns_inclusive>g->last_columns_inclusive ||
        g->last_columns_inclusive>=g->layer_columns ||
        !g->first_bottom_floor_row || g->first_bottom_floor_row>=g->layer_rows ||
        !isfinite(x) || !isfinite(y) || x<=-1e8f || x>=1e8f || y<=-1e8f || y>=1e8f)
        return false;
    scale=(int)g->tile_scale;nrow=(int)g->layer_rows;ncol=(int)g->layer_columns;
    total_height=nrow*scale;
    col=(int)x/scale;
    if (col<0) col=0;
    if (col>=ncol) col=ncol-1;
    if ((unsigned)col<g->first_columns_inclusive || (unsigned)col>g->last_columns_inclusive)
        return false;
    row=nrow-(int)((float)total_height-y)/scale;
    if (row<0) row=0;
    if (row>=nrow) row=nrow-1;

    /* Distinguish an impassable high wall from Invalid/Empty. FindHeight's
     * upper-wall sentinel is assigned as Height with the normal floor flag. */
    *out=(MarvelRingTile){(unsigned)row>=g->first_bottom_floor_row?0.0f:32767.0f,256u};
    return true;
}
