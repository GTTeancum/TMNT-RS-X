#include "stock_terrain_contacts.h"
#include <limits.h>
#include <math.h>

static bool valid_map(const MarvelCookedHeightBinding *b)
{
    return b&&b->collision&&b->rows&&b->collision->width>0&&b->collision->height>0&&
           b->count==(size_t)b->collision->width*(size_t)b->collision->height;
}

static bool box_extent(MarvelRingRect r)
{
    return r.w>0&&r.h>0&&(int64_t)r.x+r.w<=INT_MAX&&(int64_t)r.y+r.h<=INT_MAX;
}

bool marvel_stock_find_floor_3d(const MarvelCookedHeightBinding *b,MarvelRingRect r,float x,float y,
                                MarvelCookedHeight *out)
{
    if (!out||!valid_map(b)||!box_extent(r)||b->collision->tile_scale<=0) return false;
    const int t=b->collision->tile_scale;
    const int xs[5]={r.x+r.w/2,r.x,r.x+r.w-1,r.x,r.x+r.w-1};
    const int ys[5]={r.y+r.h/2,r.y,r.y,r.y+r.h-1,r.y+r.h-1};
    const bool want_center=r.w>t||r.h>t;
    MarvelCookedHeight highest={.flag=256}; /* engine HeightmapInfo.Empty */
    if (want_center&&!marvel_cooked_get_height(b->collision,b->rows,b->count,x+(float)xs[0],y+(float)ys[0],&highest))
        return false;
    for (unsigned i=1;i<5;++i) {
        MarvelCookedHeight a;
        if (!marvel_cooked_get_height(b->collision,b->rows,b->count,x+(float)xs[i],y+(float)ys[i],&a))
            return false;
        if (a.height>highest.height) highest=a;
    }
    *out=highest;
    return true;
}
bool marvel_stock_rigid_post_terrain3d(MarvelSoloBody *v,const MarvelCookedHeightBinding *b)
{
    if (!v||!box_extent(v->box)||v->box.w<3||v->box.h<3||v->box.x==INT_MAX||v->box.y==INT_MAX||
        !isfinite(v->p.z)) return false;
    if (!v->displaced_by_tick) v->previous=v->intermediate=v->p;
    const MarvelRingRect inset={v->box.x+1,v->box.y+1,v->box.w-2,v->box.h-2};
    MarvelCookedHeight a;
    if (!marvel_stock_find_floor_3d(b,inset,v->p.x,v->p.y,&a)) return false;
    v->floor_height=fminf((float)a.height,v->p.z);
    v->floor_height_ignoring_pits=fmaxf(v->floor_height,0.0f);
    return true;
}
bool marvel_stock_terrain_axis_admits(const MarvelCookedHeightBinding *b,bool ignore_walls,
                                      int column,int row,float prior_z,unsigned axis,float step,bool *out)
{
    if (!out||!valid_map(b)||axis>2u||!isfinite(prior_z)||!isfinite(step)) return false;
    if (axis==2u) {*out=true;return true;}
    if (ignore_walls) {*out=false;return true;}
    const int direction=(step>0.0f)-(step<0.0f);
    const int64_t adjacent_x=(int64_t)column-(axis==0u?direction:0);
    const int64_t adjacent_y=(int64_t)row-(axis==1u?direction:0);
    const int w=b->collision->width,h=b->collision->height;
    if (adjacent_x<0||adjacent_x>=w||adjacent_y<0||adjacent_y>=h||
        column<0||column>=w||row<0||row>=h) {
        *out=true;return true;
    }
    /* All cells here are distinct generated HeightmapInfo instances. The
     * original shared Empty singleton identity case cannot occur here. */
    const float target=(float)b->rows[(size_t)row*(size_t)w+(size_t)column].height;
    const float prev=(float)b->rows[(size_t)adjacent_y*(size_t)w+(size_t)adjacent_x].height;
    *out=target>prev&&(prior_z<target||prior_z<prev);
    return true;
}

static float affine(float a,float b,float c,float d)
{
    const volatile float p=(a/b)*c;
    return p+d;
}
bool marvel_stock_tile_depth(MarvelStockTerrainXY pos,MarvelRingRect body,
                             MarvelStockTerrainXY delta,MarvelRingRect tile,
                             uint32_t mask,const MarvelCookedHeight *selected,MarvelStockTerrainXY *result)
{
    if (!result||!box_extent(body)||!box_extent(tile)||!isfinite(pos.x)||!isfinite(pos.y)||
        !isfinite(delta.x)||!isfinite(delta.y))
        return false;

    const float left=(float)tile.x,right=(float)(tile.x+tile.w);
    const float top=(float)tile.y,bottom=(float)(tile.y+tile.h);
    const float bl=pos.x+(float)body.x,br=bl+(float)body.w;
    const float bt=pos.y+(float)body.y,bb=bt+(float)body.h;
    MarvelStockTerrainXY d={0},point={0};
    if (delta.x>0.0f&&br>left) {d.x=left-br;point.x=br;}
    else if (delta.x<0.0f&&bl<right) {d.x=right-bl;point.x=bl;}
    if (d.x!=0.0f) point.y=(bottom-bt)<(bb-top)?bt:bb;
    if (delta.y>0.0f&&bb>top) {d.y=top-bb;point.x=pos.x;point.y=bb;}
    else if (delta.y<0.0f&&bt<bottom) {d.y=bottom-bt;point.x=pos.x;point.y=bt;}
    if (d.y!=0.0f) point.x=(right-bl)<(br-left)?bl:br;

    if (selected&&delta.x!=0.0f) mask=(mask&~UINT32_C(12288))|(selected->flag&UINT32_C(12288));
    if ((d.x!=0.0f||d.y!=0.0f)&&(mask&UINT32_C(12288))) {
        const bool down=(mask&4096u)!=0;
        const float y0=down?top:bottom,dy=down?bottom-top:top-bottom,dx=right-left;
        if (dx==0||dy==0) return false;
        if (delta.x!=0.0f) d.x=affine(point.y-y0,dy,dx,left)-point.x;
        else d.y=affine(point.x-left,dx,dy,y0)-point.y;
    }
    *result=d;
    return true;
}
