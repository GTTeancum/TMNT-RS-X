#include "stock_stage01_terrain_sweep.h"
#include <limits.h>
#include <math.h>

static int clamp_index(int n,int dim)
{
    return n<0?0:n>=dim?dim-1:n;
}
static float limit(float f,float lo,float hi)
{
    return f<lo?lo:f>hi?hi:f;
}
static bool v_ok(MarvelRingPoint p)
{
    return isfinite(p.x)&&isfinite(p.y)&&isfinite(p.z)&&
           fabsf(p.x)<10000000.0f&&fabsf(p.y)<10000000.0f&&fabsf(p.z)<10000000.0f;
}
static bool mask(const MarvelCookedTileLayer *l,int x,int y,MarvelCookedTileMask *out,int32_t *tile)
{
    uint8_t effect;
    int32_t id;
    if (!marvel_cooked_tile_word(l,x,y,&id,&effect)||effect!=0||
        !marvel_stage01_collision_mask(NULL,id,effect,out)) return false;
    if (tile) *tile=id;
    return true;
}
static MarvelRingRect tile_bound(int x,int y,int grid)
{
    return (MarvelRingRect){x*grid,y*grid,grid,grid};
}
static void borders(float *pos,float min,float max,float extent,float *collision,unsigned *type)
{
    if (*pos+min<0.0f) {
        const float depth=-*pos-min;
        *type|=131u;*collision=depth;*pos+=depth;
    }
    if (*pos+max>extent) {
        const float depth=-(*pos+max-extent);
        *type|=131u;*collision=depth;*pos+=depth;
    }
}

/* Post-correction diagonal check in the same axis. Raw sample indices
 * are not the ones used to form the corrected projected tile bounds. */
static bool slope_retries(const MarvelCookedHeightBinding *map,MarvelRingRect box,const MarvelCookedHeight *target,
                          int x0,int y0,MarvelStockTerrainXY sample,MarvelRingPoint p,MarvelRingPoint d,
                          float correction,unsigned axis,bool *reset)
{
    const MarvelCookedTileLayer *l=map->collision;
    const int scale=l->tile_scale;
    *reset=false;
    if (!(fabsf(correction)<(float)scale)) return true;
    if (axis==0u) sample.x+=correction;
    else sample.y+=correction;
    const int x=clamp_index((int)sample.x/scale,l->width);
    const int y=(int)limit((sample.y-p.z)/(float)scale,0.0f,(float)(l->height-1));
    if (x==x0&&y==y0) return true;
    const float inverse=(float)((int)l->height*scale)-sample.y;
    const int row=clamp_index(l->height-(int)inverse/scale,l->height);
    const int col=clamp_index((int)sample.x/scale,l->width);
    MarvelCookedTileMask a;
    if (!mask(l,x,y,&a,NULL)) return false;
    if (!(a.mask&12288u)) return true;
    MarvelStockTerrainXY depth;
    if (!marvel_stock_tile_depth(sample,box,(MarvelStockTerrainXY){d.x,d.y},
                                  tile_bound(col,row,scale),a.mask_with_flip,target,&depth))
        return false;
    const float length=(float)sqrt((double)(depth.x*depth.x+depth.y*depth.y));
    *reset=length!=0.0f;
    return true;
}

bool marvel_stock_stage01_sweep(MarvelSoloBody *b,MarvelStockDisplacement *motion,
                                 const MarvelCookedHeightBinding *map,const MarvelStockTerrainSweepOps *op)
{
    if (!b||!motion||!map||!map->collision||!op||!op->publish_owner_position_if_same_body||
        !op->read_freeze_tile_speed_modifiers||!v_ok(b->p)||!v_ok(b->intermediate)||
        b->box.w<=0||b->box.h<=0||b->box.w>4096||b->box.h>4096||
        b->box.x<-4096||b->box.x>4096||b->box.y<-4096||b->box.y>4096)
        return false;
    if (!(b->mask&MARVEL_BODY_PLAYFIELD)) return true;
    const MarvelCookedTileLayer *l=map->collision;
    if (l->tile_scale<=1||l->width<=0||l->height<=0||motion->inside_pit||motion->was_inside_pit||
        !marvel_cooked_string_equals(l->tileset_asset,"Editor\\collisionkit"))
        return false;

    const int scale=l->tile_scale;
    const float L=(float)b->box.x,R=(float)(b->box.x+b->box.w);
    const float T=(float)b->box.y,H=(float)b->box.h;
    const MarvelRingPoint anchor=b->intermediate;
    MarvelRingPoint p=anchor;
    MarvelRingPoint d={b->p.x-p.x,b->p.y-p.y,b->p.z-p.z};
    const MarvelRingPoint orig=d;
    const float len=(float)sqrt((double)((d.x*d.x+d.y*d.y)+d.z*d.z));
    const float fraction=len>(float)scale?limit((float)(scale-1)/len,.01f,1.0f):1.0f;
    bool stop=false;
    for (float progress=0.0f;len>0.0f&&!stop&&progress<1.0f;progress+=fraction) {
        for (unsigned axis=0;axis<=2;++axis) {
            float *coordinate=axis==0u?&p.x:axis==1u?&p.y:&p.z;
            float *remaining=axis==0u?&d.x:axis==1u?&d.y:&d.z;
            const float base=axis==0u?anchor.x:axis==1u?anchor.y:anchor.z;
            const float amount=*remaining*fminf(1.0f,fraction+progress);
            if (amount==0.0f) continue;
            const MarvelRingPoint before=p;
            *coordinate=base+amount;
            const float xmin=L+(d.x>0.0f?before.x:p.x);
            const float xmax=R+(d.x<0.0f?before.x:p.x);
            const float ymin=(d.y>0.0f?before.y:p.y)+T;
            const float ymax=((d.y<0.0f?before.y:p.y)+T)+H;
            const int xl=clamp_index((int)(xmin/(float)scale),l->width);
            const int xr=clamp_index((int)ceil((double)(xmax/(float)scale))-1,l->width);
            const int yl=clamp_index((int)(ymin/(float)scale),l->height);
            const int yr=clamp_index((int)ceil((double)(ymax/(float)scale))-1,l->height);
            for (int j=yl;j<=yr;++j) {
                const int y=orig.y>0.0f?j:yr-(j-yl);
                for (int i=xl;i<=xr;++i) {
                    const int x=orig.x<0.0f?xr-(i-xl):i;
                    MarvelStockTerrainXY pos={(float)(x*scale+scale/2),(float)(y*scale+scale/2)};
                    if (x==xl) pos.x=L+p.x;
                    else if (x==xr) pos.x=R+p.x;
                    else if (orig.x<0.0f) pos.x=L+p.x;
                    else if (orig.x>0.0f) pos.x=R+p.x;
                    if (y==yl) pos.y=p.y+T;
                    else if (y==yr) pos.y=(p.y+T)+H;
                    else if (orig.y<0.0f) pos.y=p.y+T;
                    else if (orig.y>0.0f) pos.y=(p.y+T)+H;
                    MarvelCookedHeight actual;
                    MarvelCookedTileMask raw;
                    int32_t id;
                    bool collide;
                    if (!marvel_cooked_get_height(l,map->rows,map->count,pos.x,pos.y,&actual)||
                        !mask(l,x,y,&raw,&id)||
                        !marvel_stock_terrain_axis_admits(map,b->ignore_walls,x,y,before.z,axis,amount,&collide))
                        return false;
                    const bool falls_from_on_or_above=(floor((double)anchor.z)>=(double)actual.height)&&d.z<0.0f;
                    if (!collide) continue;
                    float z=(float)actual.height;
                    if (op->owner_can_treat_pit_like_floor) z=fmaxf(0.0f,z);
                    if (z>p.z) {
                        if (axis==2u) {
                            const float depth_z=p.z-z;
                            if (depth_z!=0.0f) {
                                b->terrain_collision.z=depth_z;
                                b->terrain_flags|=raw.mask;
                                if (d.z!=0.0f) p.z=z;
                            }
                        } else if (!falls_from_on_or_above) {
                            MarvelStockTerrainXY dep,approach={axis==0u?amount:0.0f,axis==1u?amount:0.0f};
                            if (!marvel_stock_tile_depth((MarvelStockTerrainXY){p.x,p.y},b->box,approach,
                                                         tile_bound(x,y,scale),raw.mask_with_flip,&actual,&dep))
                                return false;
                            float correction=axis==0u?dep.x:dep.y;
                            if (fabsf(correction)>fabsf(amount)) correction=-amount;
                            if ((correction!=0.0f||(axis==0u?dep.y:dep.x)!=0.0f)&&*remaining!=0.0f) {
                                *remaining+=correction;
                                *coordinate+=correction;
                                bool reset;
                                if (!slope_retries(map,b->box,&actual,x,y,pos,p,d,correction,axis,&reset))
                                    return false;
                                if (reset) {
                                    *coordinate=base;
                                    *remaining+=correction;
                                }
                                float *stored=axis==0u?&b->terrain_collision.x:&b->terrain_collision.y;
                                if (fabsf(correction)>fabsf(*stored)) {
                                    *stored+=correction;
                                    b->terrain_flags|=raw.mask;
                                }
                                /* Horizontal collision stops later
                                 * interpolation fractions, not this scan. */
                                stop=true;
                            }
                        }
                    }
                    /* Every admitted Stage01 collision tile has the source
                     * zero velocity modifier (id0 Pass; others Stop).
                     * Preserve the original landing/freeze gate before write. */
                    if (falls_from_on_or_above&&axis==2u&&p.z==z&&b->speed.z<0.0f&&
                        !(raw.mask&16u)&&!op->read_freeze_tile_speed_modifiers(op->actor))
                        motion->playfield_passive_speed=(MarvelRingPoint){0};
                    (void)id;
                }
            }
        }
    }
    if (b->wall_bound_x&&(b->collide_with_tiles&131u))
        borders(&p.x,L,R,(float)((int)l->width*scale),&b->terrain_collision.x,&b->terrain_flags);
    if (b->wall_bound_y&&(b->collide_with_tiles&131u))
        borders(&p.y,T,T+H,(float)((int)l->height*scale),&b->terrain_collision.y,&b->terrain_flags);
    if (!v_ok(p)) return false;
    if (!marvel_stock_rigid_body_set_position(b,motion,p)) return false;
    b->intermediate=b->p;
    return op->publish_owner_position_if_same_body(op->actor,b);
}
