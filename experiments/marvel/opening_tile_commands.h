#ifndef OPENING_TILE_COMMANDS_H
#define OPENING_TILE_COMMANDS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <limits.h>
#include <math.h>

typedef struct { uint8_t r,g,b,a; } MtcColor;
typedef struct { unsigned x,y,w,h; } MtcRect;
typedef struct { int32_t id; unsigned texture_id,effect; } MtcCell;
typedef struct {
    unsigned width,height,source_tile_size,grid;
    float priority;
    float drift_speed_x,drift_speed_y,drift_x,drift_y;
    bool hidden,force_hidden,collision_layer;
    MtcColor color_tint;
    /* Renderer queue, not this helper, owns applying this tint. */
    bool has_forced_tint;
    MtcColor forced_tint;
} MtcLayer;
typedef struct { float x,y,size_x,size_y,zoom; } MtcCamera;
typedef struct { uintptr_t native_texture; unsigned width,height; } MtcTexture;
typedef struct { int32_t current_frame; unsigned size_x; } MtcBoundAnim;
typedef struct {
    uintptr_t texture;
    MtcRect source;
    float x,y,priority;
    unsigned exact_sprite_effect;
    MtcColor raw_layer_color;
} MtcTileCommand;
typedef struct {
    void *ctx;
    bool (*read_cell)(void *,unsigned,unsigned,MtcCell *);
    bool (*resolve_texture)(void *,unsigned,MtcTexture *);
    /* false means invalid/unsupported metadata. true + no bound anim leaves id unchanged. */
    bool (*bind_anim)(void *,int32_t,bool *bound,MtcBoundAnim *);
    bool (*submit_tile_in_active_renderer)(void *,const MtcTileCommand *);
} MtcTileOps;

/* Exactly one normal item for visible noncollision tiles. Caller inserts at
 * layer-list position and real renderer uses current nullable layer ForcedTint. */
static inline bool mtc_queue_visible_tiles(const MtcLayer *l)
{ return l&&!l->collision_layer&&!l->hidden&&!l->force_hidden; }
static inline bool mtc_canonical_ground(const MtcLayer *l,const MtcTexture *base)
{
    return mtc_queue_visible_tiles(l)&&base&&base->native_texture&&
        l->width==702&&l->height==102&&l->source_tile_size==8&&l->grid==8&&
        l->drift_speed_x==0.0f&&l->drift_speed_y==0.0f&&base->width==176&&base->height==104;
}
static inline bool mtc_tick_drift(MtcLayer *l,float dt)
{
    if (!l||!isfinite(dt)||dt<0.0f||!isfinite(l->drift_speed_x)||
        !isfinite(l->drift_speed_y)) return false;
    l->drift_x+=l->drift_speed_x*dt;
    l->drift_y+=l->drift_speed_y*dt;
    return isfinite(l->drift_x)&&isfinite(l->drift_y);
}
static inline bool mtc_post_tick_drift(MtcLayer *l)
{
    if (!l||!l->grid||!l->width||!l->height) return false;
    if (l->drift_speed_x!=0.0f) l->drift_x=fmodf(l->drift_x,(float)l->width*(float)l->grid);
    if (l->drift_speed_y!=0.0f) l->drift_y=fmodf(l->drift_y,(float)l->height*(float)l->grid);
    return isfinite(l->drift_x)&&isfinite(l->drift_y);
}
typedef struct { int32_t frame; float elapsed; } MtcTileClock;
static inline bool mtc_tile_clock_tick(MtcTileClock *clock,int32_t frame_count,
    float delay,float dt)
{
    if (!clock||frame_count<=0||clock->frame<0||clock->frame>=frame_count||
        !isfinite(dt)||dt<0.0f||!isfinite(delay)||delay<=0.0f||
        !isfinite(clock->elapsed+dt)||clock->elapsed<0.0f) return false;
    clock->elapsed+=dt;
    while (clock->elapsed>=delay) {
        float before=clock->elapsed;
        clock->elapsed-=delay;
        if (before==clock->elapsed) return false;
        clock->frame=(clock->frame+1)%frame_count;
    }
    return true;
}
typedef struct { unsigned first, count; float local_origin,unwrapped_grid_start; } MtcSpan;
static inline unsigned mtc_pos_mod(int32_t x,unsigned w)
{
    int32_t r=x%(int32_t)w;
    return (unsigned)(r<0?r+(int32_t)w:r);
}
static inline bool mtc_span(float raw_cam,float effective_view,unsigned collision_cells,
    unsigned collision_grid,unsigned cells,unsigned layer_grid,
    float speed,float drift,MtcSpan *out)
{
    if (!out||!isfinite(raw_cam)||!isfinite(effective_view)||effective_view<=0.0f||
        !collision_cells||!collision_grid||!cells||!layer_grid||cells>INT32_MAX||
        !isfinite(speed)||!isfinite(drift)) return false;
    float cam=truncf(raw_cam);
    float denom=(float)collision_cells*(float)collision_grid-effective_view;
    float ratio=denom==0.0f ? 0.0f : cam/denom;
    float off=ratio*((float)cells*(float)layer_grid-effective_view);
    bool wrap=speed!=0.0f;
    if (wrap) off+=drift;
    double start=floor((double)(off/(float)layer_grid));
    double span=ceil((double)(effective_view/(float)layer_grid))+1.0;
    if (!isfinite(start)||start<INT32_MIN||start>INT32_MAX||
        !isfinite(span)||span<1.0||span>8192) return false; /* bounded native camera inputs */
    int32_t first=(int32_t)start;
    if (!wrap) {
        if (first<0) first=0;
        if (first>(int32_t)cells) first=(int32_t)cells;
    }
    unsigned count=(unsigned)span;
    if (!wrap&&count>cells-(unsigned)first) count=cells-(unsigned)first;
    float origin=truncf(cam-off),grid_start=(float)first*(float)layer_grid;
    if (!isfinite(origin)||!isfinite(grid_start)) return false;
    *out=(MtcSpan){wrap?mtc_pos_mod(first,cells):(unsigned)first,count,origin,grid_start};
    return true;
}
/* Invoke when this TileLayer item is visited in actual world order after its
 * ForcedTint is installed. The backend adds only its live Renderer.Offset. */
static inline bool mtc_render_layer(const MtcLayer *l,const MtcLayer *collision,
    const MtcCamera *c,const MtcTileOps *ops)
{
    if (!l||!collision||!collision->collision_layer||!c||!ops||
        !ops->read_cell||!ops->bind_anim||!ops->resolve_texture||
        !ops->submit_tile_in_active_renderer) return false;
    if (!mtc_queue_visible_tiles(l)) return true;
    if (!isfinite(c->zoom)||c->zoom<=0.0f||!l->source_tile_size||!isfinite(l->priority))
        return false;
    MtcTexture base;
    if (!ops->resolve_texture(ops->ctx,0,&base)||!base.native_texture) return false;
    unsigned atlas_cols=base.width/l->source_tile_size;
    unsigned atlas_rows=base.height/l->source_tile_size;
    if (!atlas_cols||!atlas_rows) return false;
    MtcSpan sx,sy;
    if (!mtc_span(c->x,c->size_x/c->zoom,collision->width,collision->grid,l->width,l->grid,
                  l->drift_speed_x,l->drift_x,&sx)||
        !mtc_span(c->y,c->size_y/c->zoom,collision->height,collision->grid,l->height,l->grid,
                  l->drift_speed_y,l->drift_y,&sy)||
        (uint64_t)sx.count*sy.count>65536) return false;
    float y=sy.local_origin;
    for (unsigned row=0;row<sy.count;++row,y+=(float)l->grid) {
        unsigned tile_y=(unsigned)(((uint64_t)sy.first+row)%l->height);
        float x=sx.local_origin;
        for (unsigned col=0;col<sx.count;++col,x+=(float)l->grid) {
            unsigned tile_x=(unsigned)(((uint64_t)sx.first+col)%l->width);
            MtcCell tile;
            if (!ops->read_cell(ops->ctx,tile_x,tile_y,&tile)) return false;
            if (!tile.id) continue;
            if (tile.id<0||tile.effect>3) return false;
            bool bound;
            MtcBoundAnim a;
            if (!ops->bind_anim(ops->ctx,tile.id,&bound,&a)) return false;
            if (bound&&(!a.size_x||a.current_frame<0)) return false;
            uint64_t index=(unsigned)tile.id-1u;
            if (bound) index+=(uint64_t)(unsigned)a.current_frame*a.size_x;
            if (index>=(uint64_t)atlas_cols*atlas_rows) return false;
            MtcTexture target=base;
            if (tile.texture_id&&!ops->resolve_texture(ops->ctx,tile.texture_id,&target))
                return false;
            unsigned px=(unsigned)(index%atlas_cols)*l->source_tile_size;
            unsigned py=(unsigned)(index/atlas_cols)*l->source_tile_size;
            unsigned size=l->source_tile_size;
            if (!target.native_texture||target.width<px||target.width-px<size||
                target.height<py||target.height-py<size) return false;
            MtcTileCommand cmd={target.native_texture,{px,py,size,size},
                x+sx.unwrapped_grid_start,y+sy.unwrapped_grid_start,l->priority,
                tile.effect,l->color_tint};
            if (!ops->submit_tile_in_active_renderer(ops->ctx,&cmd)) return false;
        }
    }
    return true;
}
#endif
