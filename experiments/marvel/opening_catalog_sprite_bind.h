#ifndef OPENING_CATALOG_SPRITE_BIND_H
#define OPENING_CATALOG_SPRITE_BIND_H
#include "stock_animation_catalog.h"
#include <math.h>
#include <limits.h>

typedef struct { float x,y,z; } McsWorld;
typedef struct { uint8_t r,g,b,a; } McsColor;
typedef struct { uintptr_t native; unsigned width,height; } McsTexture;
typedef enum { MCS_SIMPLE,MCS_INDEXED } McsProgram;
typedef enum { MCS_BODY,MCS_SHADOW_BLOB } McsRole;
typedef enum { MCS_ERROR=-1,MCS_SKIPPED=0,MCS_SUBMITTED=1 } McsDrawResult;
typedef struct {
    const MarvelStockAnimCatalog *catalog;
    const MarvelStockAnimator *animator;
    MarvelCookedBytes exact_owner_set_directory;
    uint64_t sampled_epoch;
    McsRole role;
    /* from ordered registry / class Render guards, not IsVisibleOnScreen */
    bool actual_render_admission, scoped_ordinary_branch;
    bool hflip,vflip;
    bool palette_enabled,actual_indexed_data_bound;
    bool actual_live_shader_supported;
    int32_t texture_variant,effective_palette_row;
    float anchor_x,anchor_y,scale,rotation,priority;
    McsColor raw_anim_color;
    McsTexture actual_alternate_atlas;
} McsAnimatorView;
typedef struct {
    McsRole role;
    McsProgram program;
    McsTexture atlas;
    MarvelCookedRect source;
    int32_t current_clip,resolved_frame;
    size_t atlas_slot;
    float anchor_x,anchor_y,origin_x,origin_y,scale,rotation,priority;
    unsigned sprite_effects;
    McsColor raw_anim_color;
} McsDraw;
typedef struct {
    void *ctx;
    /* Scope: actual atlas path = current animation-set directory + serialized filename. */
    bool (*resolve_atlas)(void *,MarvelCookedBytes set_dir,MarvelCookedBytes filename,McsTexture *);
    /* Scope: joins Animations root plus exact serialized ShaderPaletteFile. */
    bool (*resolve_palette)(void *,MarvelCookedBytes palette_file,McsTexture *);
    /* Flush current batch; inherit actual position/viewport/scale/target/projection.
     * This exact AnimatorData push uses clear=false, depth=true. */
    bool (*push_indexed)(void *,McsTexture,int32_t row,float row_center);
    bool (*pop_indexed)(void *);
    /* Actual renderer vector overload: applies its own offset/tint once. */
    bool (*draw_vector_sprite)(void *,const McsDraw *);
    /* Optional uncommon visibility-zone helper: actual native TransformBox.
     * This is a diagnostics/visibility service, not a render cull. */
    bool (*transform_native_zone)(void *,MarvelCookedRect local,float anchor_x,
        float anchor_y,float scale,float radians,bool flip_x,bool flip_y,MarvelCookedRect *);
} McsOps;

static inline bool mcs_stock_depth(float base,float step,float physical_sort_y,float field_height,
    bool is_3d,bool is_background,bool flat,float *out_priority,float *out_ratio)
{
    if (!out_priority||!out_ratio||!isfinite(base)||!isfinite(step)) return false;
    *out_ratio=0.0f;
    if (!is_3d||is_background) { *out_priority=base; return true; }
    if (!isfinite(physical_sort_y)||!isfinite(field_height)||field_height<=0.0f)
        return false;
    float ratio=physical_sort_y/field_height;
    if (ratio<0.0f) ratio=0.0f;
    if (ratio>1.0f) ratio=1.0f;
    *out_ratio=ratio;
    *out_priority=base+((flat?1.0f:.5f)-ratio/2.0f)*step;
    return isfinite(*out_priority);
}
static inline bool mcs_allowed_box_coord(float x)
{ return isfinite(x)&&(double)x>=(double)INT32_MIN&&(double)x<=(double)INT32_MAX; }
static inline bool mcs_rect_coord64(int64_t x)
{ return x>=INT32_MIN&&x<=INT32_MAX; }
/* Source-visible rectangle from exact current frame. This is independent of
 * the actual draw, whose upper-frame fallback is different from GetFrameRect. */
static inline bool mcs_visibility_zone(const McsAnimatorView *v,const McsOps *ops,
    MarvelCookedRect *out)
{
    if (!v||!v->catalog||!v->animator||!out||
        !mcs_allowed_box_coord(v->anchor_x)||!mcs_allowed_box_coord(v->anchor_y)) return false;
    const MarvelStockAnimFrameRecord *f=marvel_stock_animation_frame(v->catalog,
                                           v->animator->clip,v->animator->frame);
    if (!f||!mcs_allowed_box_coord(f->value.x)||!mcs_allowed_box_coord(f->value.y)) return false;
    MarvelCookedRect r=f->value.atlas_rect;
    r.x=(int32_t)f->value.x; r.y=(int32_t)f->value.y;
    if (r.w<=0) { *out=r; return true; }
    if (v->scale!=1.0f||v->rotation!=0.0f)
        return ops&&ops->transform_native_zone&&ops->transform_native_zone(ops->ctx,r,
             v->anchor_x,v->anchor_y,v->scale,v->rotation,v->hflip,v->vflip,out);
    int64_t x=(int64_t)r.x,y=(int64_t)r.y;
    if (v->hflip) x=-(int64_t)r.w-x;
    if (v->vflip) y=-(int64_t)r.h-y;
    x+=(int32_t)v->anchor_x; y+=(int32_t)v->anchor_y;
    if (!mcs_rect_coord64(x)||!mcs_rect_coord64(y)) return false;
    r.x=(int32_t)x; r.y=(int32_t)y;
    *out=r;
    return true;
}
static inline bool mcs_rect_fits_texture(MarvelCookedRect r,McsTexture t)
{
    return t.native&&r.x>=0&&r.y>=0&&r.w>0&&r.h>0&&
        (uint64_t)(unsigned)r.x+(unsigned)r.w<=t.width&&
        (uint64_t)(unsigned)r.y+(unsigned)r.h<=t.height;
}
/* Called from one real body or independent blob animator visitor. Epoch,
 * animation-data binding and known live shader are required. Don't invoke
 * once for NORMAL and again for FLAT as a fallback. */
static inline McsDrawResult mcs_submit_catalog_sprite(const McsAnimatorView *v,
    uint64_t current_epoch,const McsOps *ops)
{
    if (!v||!ops||!v->animator||!current_epoch||v->sampled_epoch!=current_epoch)
        return MCS_ERROR;
    const MarvelStockAnimator *a=v->animator;
    if (!v->actual_render_admission||!a->visible||(a->blink_type==3&&!a->is_blinking))
        return MCS_SKIPPED;
    if (!v->scoped_ordinary_branch||!v->actual_live_shader_supported||
        !v->catalog||!a->has_data||!ops->draw_vector_sprite||
        !isfinite(v->anchor_x)||!isfinite(v->anchor_y)||!isfinite(v->priority)||
        !isfinite(v->scale)||!isfinite(v->rotation)||
        v->texture_variant<0||a->frame<0) return MCS_ERROR;
    const MarvelStockAnimCatalog *c=v->catalog;
    MarvelCookedClip clip;
    if (!marvel_stock_animation_clip(c,a->clip,&clip)||!clip.frame_count||
        clip.frame_count>(size_t)INT32_MAX||!c->ntextures||c->meta.base_texture_count<0)
        return MCS_ERROR;
    int32_t frame=a->frame;
    if ((size_t)frame>=clip.frame_count) frame=(int32_t)(clip.frame_count-1);
    const MarvelStockAnimFrameRecord *f=marvel_stock_animation_frame(c,a->clip,frame);
    if (!f) return MCS_ERROR;
    bool indexed=v->palette_enabled&&v->actual_indexed_data_bound;
    if (v->role==MCS_SHADOW_BLOB&&indexed) return MCS_ERROR; /* scoped blob material is Simple */
    McsTexture palette={0};
    float center=0.0f;
    if (indexed) {
        if (!ops->resolve_palette||!ops->push_indexed||!ops->pop_indexed||
            !c->meta.shader_palette.size||v->effective_palette_row<0||
            !ops->resolve_palette(ops->ctx,c->meta.shader_palette,&palette)||!palette.native||
            !palette.width||(unsigned)v->effective_palette_row>=palette.height)
            return MCS_ERROR;
        center=((float)v->effective_palette_row+.5f)/(float)palette.height;
    }
    MarvelCookedRect r=f->value.atlas_rect;
    McsDraw d={0};
    if (r.w>0) {
        int64_t requested=(int64_t)v->texture_variant*c->meta.base_texture_count+
                          f->value.texture_id;
        if (requested>INT32_MAX||!isfinite(f->value.x)||!isfinite(f->value.y))
            return MCS_ERROR;
        size_t slot=(size_t)requested;
        if (slot>=c->ntextures) slot=0;
        McsTexture tex=v->actual_alternate_atlas;
        if (v->texture_variant||!tex.native) {
            if (!ops->resolve_atlas||!v->exact_owner_set_directory.size||
                !ops->resolve_atlas(ops->ctx,v->exact_owner_set_directory,c->textures[slot],&tex))
                return MCS_ERROR;
        }
        if (!mcs_rect_fits_texture(r,tex)) return MCS_ERROR;
        float ox=-f->value.x,oy=-f->value.y;
        if (v->hflip) ox=(float)r.w-ox;
        if (v->vflip) oy=(float)r.h-oy;
        d=(McsDraw){v->role,indexed?MCS_INDEXED:MCS_SIMPLE,tex,r,a->clip,frame,slot,
            v->anchor_x,v->anchor_y,ox,oy,v->scale,v->rotation,v->priority,
            (v->hflip?1u:0u)|(v->vflip?2u:0u),v->raw_anim_color};
    }
    if (indexed&&!ops->push_indexed(ops->ctx,palette,v->effective_palette_row,center))
        return MCS_ERROR;
    bool submitted=r.w<=0||ops->draw_vector_sprite(ops->ctx,&d);
    bool popped=!indexed||ops->pop_indexed(ops->ctx);
    if (!submitted||!popped) return MCS_ERROR;
    return r.w<=0?MCS_SKIPPED:MCS_SUBMITTED;
}
#endif
