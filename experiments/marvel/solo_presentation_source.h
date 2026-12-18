#ifndef MARVEL_OPENING_SOLO_PRESENTATION_REVIEW_H
#define MARVEL_OPENING_SOLO_PRESENTATION_REVIEW_H
/* Original standalone review bundle, source only. No art, no substitutes,
 * executable loop, raster backend, or runtime verification. */
#ifndef OPENING_RENDER_QUEUE_H
#define OPENING_RENDER_QUEUE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>

typedef enum { MQR_DRAW, MQR_FLAT, MQR_SHADOW_MARKER } MqrItemType;
typedef struct {
    size_t insertion;
    uintptr_t sublayer;
    float priority;
    uint32_t tint_rgba;
    bool has_tint;
    MqrItemType type;
} MqrItem;
typedef struct { MqrItem *items; size_t used, capacity; } MqrQueue;

static inline bool mqr_insert_sublayer(MqrQueue *q, uintptr_t sublayer,
    bool is_3d, bool can_render_flat, float flat_priority, float normal_priority,
    bool has_tint, uint32_t tint)
{
    bool make_flat = is_3d && can_render_flat;
    size_t count = make_flat ? 2u : 1u;
    if (!q || !q->items || q->used > q->capacity ||
        count > q->capacity - q->used || !sublayer ||
        !isfinite(normal_priority) || (make_flat && !isfinite(flat_priority)))
        return false;
    if (make_flat) {
        size_t i = q->used++;
        q->items[i] = (MqrItem){i,sublayer,flat_priority,tint,has_tint,MQR_FLAT};
    }
    size_t i = q->used++;
    q->items[i] = (MqrItem){i,sublayer,normal_priority,tint,has_tint,MQR_DRAW};
    return true;
}
static inline bool mqr_insert_shadow(MqrQueue *q, float shadow_priority)
{
    if (!q || !q->items || q->used >= q->capacity || !isfinite(shadow_priority))
        return false;
    size_t i = q->used++;
    q->items[i] = (MqrItem){i,0,shadow_priority,0,false,MQR_SHADOW_MARKER};
    return true;
}
static inline int mqr_compare_item(const void *pa, const void *pb)
{
    const MqrItem *a=pa,*b=pb;
    return a->priority>b->priority ? -1 : a->priority<b->priority ? 1 :
        a->insertion<b->insertion ? -1 : a->insertion>b->insertion ? 1 : 0;
}
static inline bool mqr_sort(MqrQueue *q)
{
    if (!q || !q->items || q->used > q->capacity) return false;
    qsort(q->items,q->used,sizeof q->items[0],mqr_compare_item);
    return true;
}

typedef enum {
    MQR_SET_ITEM_FORCED_TINT, MQR_DRAW_NORMAL, MQR_DRAW_FLAT,
    MQR_DRAW_SHADOW, MQR_BEGIN_SHADOW_TARGET, MQR_END_SHADOW_TARGET,
    MQR_COMPOSITE_SHADOW_TARGET
} MqrWorldOp;
typedef bool (*MqrWorldFn)(void *ctx, MqrWorldOp op, const MqrItem *item);

/* Sort successfully first. Shadow target callback owns transparent clear,
 * active camera RenderTarget push/pop and single rect submission. */
static inline bool mqr_emit_queue(const MqrQueue *q, bool shadows_enabled,
    bool editor, bool has_shadow_target, MqrWorldFn emit, void *ctx)
{
    if (!q || !q->items || q->used > q->capacity || !emit) return false;
    bool combine = !editor && has_shadow_target;
    for (size_t i=0;i<q->used;++i) {
        const MqrItem *at=&q->items[i];
        if (!emit(ctx,MQR_SET_ITEM_FORCED_TINT,at)) return false;
        if (at->type==MQR_DRAW) {
            if (!emit(ctx,MQR_DRAW_NORMAL,at)) return false;
        } else if (at->type==MQR_FLAT) {
            if (shadows_enabled && !combine && !emit(ctx,MQR_DRAW_SHADOW,at)) return false;
            if (!emit(ctx,MQR_DRAW_FLAT,at)) return false;
        } else if (at->type==MQR_SHADOW_MARKER && shadows_enabled && combine) {
            if (!emit(ctx,MQR_BEGIN_SHADOW_TARGET,at)) return false;
            for (size_t j=0;j<q->used;++j)
                if (q->items[j].type==MQR_FLAT && !emit(ctx,MQR_DRAW_SHADOW,&q->items[j]))
                    return false;
            if (!emit(ctx,MQR_END_SHADOW_TARGET,at) ||
                !emit(ctx,MQR_COMPOSITE_SHADOW_TARGET,at)) return false;
        }
    }
    return true;
}

/* Target semantics defined by the ordered pass table; callbacks consume
 * actual camera resources/state and retain ownership of the last open batch. */
typedef enum {
    MQR_BEGIN_SCENE_FROM_PARENT, MQR_BEGIN_CAMERA_WORLD, MQR_END_BATCH,
    MQR_PLAYFIELD, MQR_CAMERA_HUD_WRAPPED, MQR_CLEAR_HUD_TARGET,
    MQR_BEGIN_WORLD_OVERLAY, MQR_DRAW_WORLD_OVERLAY,
    MQR_BEGIN_WORLD_DAMAGE, MQR_DAMAGE_NUMBERS,
    MQR_BEGIN_CAMERA_HUD, MQR_DRAW_CAMERA_HUD, MQR_BEGIN_WIPE_TARGET,
    MQR_DRAW_CAMERA_WIPE, MQR_END_AND_DETACH_WIPE_TARGET,
    MQR_BEGIN_OUTPUT_WORLD, MQR_CONTEXT_UNDER_WORLD, MQR_DRAW_OUTPUT_WORLD,
    MQR_BEGIN_OUTPUT_HUD, MQR_DRAW_OUTPUT_HUD,
    MQR_BEGIN_OUTPUT_WIPE, MQR_DRAW_OUTPUT_WIPE,
    MQR_CAMERA_GRID, MQR_DRAW_GLOBAL_HUD
} MqrPass;
typedef struct {
    float camera_x,camera_y,zoom,scene_offset_x,scene_offset_y,shake_x,shake_y;
    bool has_alpha_mask, hide_world_overlay, hide_hud, scene_hud, camera_hud;
    bool scene_hud_updates_time;
    int cheat_hide_level;
} MqrFrame;
typedef struct {
    MqrFrame input;
    float world_begin_x,world_begin_y,renderer_offset_x,renderer_offset_y,output_scale;
    bool disable_world_button_flash;
} MqrPassState;
typedef bool (*MqrPassFn)(void *ctx, MqrPass action, const MqrPassState *state);

static inline bool mqr_emit_one_active_camera(MqrFrame f, MqrPassFn emit, void *ctx)
{
    if (!emit || !isfinite(f.camera_x) || !isfinite(f.camera_y) ||
        !isfinite(f.zoom) || f.zoom <= 0.0f || !isfinite(1.0f/f.zoom) ||
        !isfinite(f.scene_offset_x+f.shake_x) ||
        !isfinite(f.scene_offset_y+f.shake_y)) return false;
    MqrPassState s = {f,floorf(f.camera_x)*-1.0f,floorf(f.camera_y)*-1.0f,
        f.scene_offset_x+f.shake_x,f.scene_offset_y+f.shake_y,1.0f/f.zoom,
        !f.scene_hud || !f.scene_hud_updates_time};
    bool wants_hud = !f.hide_hud && f.cheat_hide_level < 2;
#define MQR_EMIT_(x) do { if (!emit(ctx,(x),&s)) return false; } while (0)
    MQR_EMIT_(MQR_BEGIN_SCENE_FROM_PARENT);
    MQR_EMIT_(MQR_BEGIN_CAMERA_WORLD); MQR_EMIT_(MQR_PLAYFIELD); MQR_EMIT_(MQR_END_BATCH);
    if (f.camera_hud) MQR_EMIT_(MQR_CAMERA_HUD_WRAPPED);
    MQR_EMIT_(MQR_CLEAR_HUD_TARGET); MQR_EMIT_(MQR_END_BATCH);
    MQR_EMIT_(MQR_BEGIN_WORLD_OVERLAY);
    if (!f.hide_world_overlay) MQR_EMIT_(MQR_DRAW_WORLD_OVERLAY);
    MQR_EMIT_(MQR_END_BATCH);
    MQR_EMIT_(MQR_BEGIN_WORLD_DAMAGE); MQR_EMIT_(MQR_DAMAGE_NUMBERS); MQR_EMIT_(MQR_END_BATCH);
    if (wants_hud) {
        MQR_EMIT_(MQR_BEGIN_CAMERA_HUD); MQR_EMIT_(MQR_DRAW_CAMERA_HUD); MQR_EMIT_(MQR_END_BATCH);
    }
    MQR_EMIT_(MQR_BEGIN_WIPE_TARGET);
    if (f.camera_hud) MQR_EMIT_(MQR_DRAW_CAMERA_WIPE);
    MQR_EMIT_(MQR_END_AND_DETACH_WIPE_TARGET);
    MQR_EMIT_(MQR_BEGIN_OUTPUT_WORLD); MQR_EMIT_(MQR_CONTEXT_UNDER_WORLD);
    MQR_EMIT_(MQR_DRAW_OUTPUT_WORLD); MQR_EMIT_(MQR_END_BATCH);
    MQR_EMIT_(MQR_BEGIN_OUTPUT_HUD); MQR_EMIT_(MQR_DRAW_OUTPUT_HUD);
    if (f.has_alpha_mask) {
        MQR_EMIT_(MQR_END_BATCH);
        MQR_EMIT_(MQR_BEGIN_OUTPUT_WIPE); MQR_EMIT_(MQR_DRAW_OUTPUT_WIPE);
    }
    MQR_EMIT_(MQR_CAMERA_GRID);
    if (wants_hud && f.scene_hud) MQR_EMIT_(MQR_DRAW_GLOBAL_HUD);
#undef MQR_EMIT_
    return true;
}

typedef struct { float x,y; } MqrV2;
typedef struct { int32_t x,y,w,h; } MqrRect;
typedef struct { uint8_t r,g,b,a; } MqrColor;

static inline bool mqr_int_in_range(double x, int32_t *out)
{
    if (!isfinite(x) || x<(double)INT32_MIN || x>(double)INT32_MAX) return false;
    *out=(int32_t)x;
    return true;
}
static inline double mqr_round_even(float f)
{
    double d=(double)f, low=floor(d), frac=d-low;
    return (frac>.5 || (frac==.5 && fmod(low,2.0)!=0.0)) ? low+1.0 : low;
}
/* Validate tex dims and only support nonempty source/destination rectangles.
 * Source UV clipping against actual texture remains caller/backend policy. */
static inline bool mqr_rect_args(MqrV2 src, MqrV2 src_size, MqrV2 dst,
    MqrV2 dst_size, MqrV2 renderer_offset, int32_t tw, int32_t th,
    MqrRect *source, MqrRect *destination)
{
    if (tw<=0 || th<=0 || !source || !destination) return false;
    if (src_size.x==0.0f && src_size.y==0.0f) src_size=(MqrV2){(float)tw,(float)th};
    if (dst_size.x==0.0f && dst_size.y==0.0f) dst_size=(MqrV2){(float)tw,(float)th};
    MqrRect a,b;
    if (!mqr_int_in_range(trunc((double)src.x),&a.x) ||
        !mqr_int_in_range(trunc((double)src.y),&a.y) ||
        !mqr_int_in_range(trunc((double)src_size.x),&a.w) ||
        !mqr_int_in_range(trunc((double)src_size.y),&a.h) ||
        !mqr_int_in_range(mqr_round_even(dst.x+renderer_offset.x),&b.x) ||
        !mqr_int_in_range(mqr_round_even(dst.y+renderer_offset.y),&b.y) ||
        !mqr_int_in_range(trunc((double)dst_size.x),&b.w) ||
        !mqr_int_in_range(trunc((double)dst_size.y),&b.h) ||
        a.w<=0 || a.h<=0 || b.w<=0 || b.h<=0) return false;
    *source=a; *destination=b;
    return true;
}

static inline bool mqr_vertex_tint(MqrColor base, bool forced,
    MqrColor force, MqrColor *vertex)
{
    if (!vertex || !base.a) return false;
    if (forced) { base.r=force.r; base.g=force.g; base.b=force.b; }
    if (base.a != 255) {
        float k=(float)base.a/255.0f;
        base=(MqrColor){(uint8_t)((float)base.r*k),(uint8_t)((float)base.g*k),
            (uint8_t)((float)base.b*k),(uint8_t)((float)base.a*k)};
    }
    *vertex=base;
    return true;
}
#endif


#ifndef OPENING_SHADER_SEMANTICS_H
#define OPENING_SHADER_SEMANTICS_H
#include <stdbool.h>
#include <math.h>

typedef struct { float r,g,b,a; } MosRgba;
typedef struct { float u,v; } MosUv;
typedef enum { MOS_INVALID=-1, MOS_DISCARD=0, MOS_SOURCE=1 } MosResult;

static inline bool mos_unit(float x)
{
    return isfinite(x) && x>=0.0f && x<=1.0f;
}
static inline bool mos_rgba_unit(MosRgba c)
{
    return mos_unit(c.r)&&mos_unit(c.g)&&mos_unit(c.b)&&mos_unit(c.a);
}
static inline MosRgba mos_modulate(MosRgba a,MosRgba b)
{
    return (MosRgba){a.r*b.r,a.g*b.g,a.b*b.b,a.a*b.a};
}

/* Source Simple/Indexed vertex stage. Inputs are the actual normalized
 * SpriteBatch tint after Renderer.DrawTexture color logic and effect diffuse. */
static inline bool mos_vertex_rgba(MosRgba sprite_tint,MosRgba diffuse,MosRgba *vertex)
{
    if (!vertex || !mos_rgba_unit(sprite_tint) || !mos_rgba_unit(diffuse)) return false;
    *vertex=mos_modulate(sprite_tint,diffuse);
    return true;
}

/* Supply semantic sampled red, never packed-memory byte guessing. Bind palette
 * at slot1 and correct PointClamp state; this helper does not read a texture. */
static inline bool mos_indexed_palette_uv(float sampled_atlas_red, int palette_row,
    unsigned palette_height, MosUv *uv)
{
    if (!uv || !mos_unit(sampled_atlas_red) || !palette_height ||
        palette_height>65535u) return false;
    unsigned row=(palette_row>=0 && (unsigned)palette_row<palette_height)
        ? (unsigned)palette_row : 0;
    *uv=(MosUv){sampled_atlas_red,((float)row+.5f)/(float)palette_height};
    return true;
}

/* Normal Simple sample is atlas output; normal Indexed sample is palette;
 * v is actual interpolated vertex RGBA. GPU MAD and near-threshold hardware
 * precision are deliberately not certified by the following C comparison. */
static inline MosResult mos_simple_or_indexed_source(MosRgba sampled,
    MosRgba v,MosRgba *source)
{
    if (!source || !mos_rgba_unit(sampled) || !mos_rgba_unit(v)) return MOS_INVALID;
    MosRgba out=mos_modulate(sampled,v);
    if (out.a<.0015f) return MOS_DISCARD;
    *source=out;
    return MOS_SOURCE;
}

/* Algebra of confirmed premultiplied blend state, not integer pixels.
 * No pre/unpremultiply, clamp, color space transform or UNORM rounding. */
static inline bool mos_alpha_blend_equation(MosRgba source,MosRgba dst,MosRgba *blend)
{
    if (!blend || !mos_rgba_unit(source) || !mos_rgba_unit(dst)) return false;
    float inv=1.0f-source.a;
    *blend=(MosRgba){source.r+dst.r*inv,source.g+dst.g*inv,
                    source.b+dst.b*inv,source.a+dst.a*inv};
    return true;
}
#endif


#ifndef OPENING_SHADOW_PROJECTION_H
#define OPENING_SHADOW_PROJECTION_H
#include <stdbool.h>
#include <stdint.h>
#include <math.h>

typedef struct {
    float x, y;
    float scale;
} MarvelBlobProjection;

static inline float marvel_compose_clamp1(float x)
{
    return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);
}

/* The values must come from the object's actual current ShadowRenderer
 * fields after stock-phase floor resolution, not from a sprite box.
 * Shape/asset and the normal renderer passes are external. */
static inline bool marvel_opening_blob_project(float x, float y, float z,
    float stored_floor, bool visible, bool force_from_pit, bool field_3d,
    MarvelBlobProjection *out)
{
    if (!out || !visible || !isfinite(x) || !isfinite(y) || !isfinite(z) ||
        !isfinite(stored_floor) ||
        ((!force_from_pit) && z <= -1.0f) || stored_floor <= -1.0f)
        return false;
    float f = stored_floor > 0.0f ? stored_floor : 0.0f;
    float h = z - f;
    if (h < 0.0f) h = 0.0f;
    *out = (MarvelBlobProjection){x, field_3d ? y - f : y,
        .75f + .25f * (1.0f - marvel_compose_clamp1(h / 80.0f))};
    return true;
}

/* Numeric subpriority only. The caller supplies resolved authored base,
 * background classification, and actual GetRenderPosition().Y. */
static inline float marvel_opening_item_priority(float base,
    bool background, bool field_3d, bool flat, float render_y,
    float playfield_height, float step)
{
    if (background || !field_3d) return base;
    return base + ((flat ? 1.0f : .5f) -
        marvel_compose_clamp1(render_y / playfield_height) / 2.0f) * step;
}

typedef struct {
    float priority;
    uint32_t insertion;
} MarvelOpeningDrawOrder;

/* Finite priorities on supported authored inputs. Negative => a draws first. */
static inline int marvel_opening_order(MarvelOpeningDrawOrder a,
    MarvelOpeningDrawOrder b)
{
    return a.priority > b.priority ? -1 : a.priority < b.priority ? 1 :
        a.insertion < b.insertion ? -1 : a.insertion > b.insertion ? 1 : 0;
}

typedef struct { int32_t source_x, source_y, width, height; } MarvelGroundCrop;

static inline bool marvel_ground01_no_render_offset(float camera_x,
    float camera_y, int32_t framebuffer_width, int32_t framebuffer_height,
    int32_t texture_width, int32_t texture_height, MarvelGroundCrop *out)
{
    if (!out || !isfinite(camera_x) || !isfinite(camera_y) ||
        framebuffer_width <= 0 || framebuffer_height <= 0 ||
        framebuffer_width > texture_width || framebuffer_height > texture_height)
        return false;
    /* Integer authored Ground01 node at (320,0), no parallax or origin.
     * Bound doubles before signed cast and reject unsupported partial crops. */
    double u = floor((double)camera_x) - 320.0;
    double v = floor((double)camera_y);
    if (u < 0 || v < 0 || u > (double)(texture_width-framebuffer_width) ||
        v > (double)(texture_height-framebuffer_height))
        return false;
    *out = (MarvelGroundCrop){(int32_t)u,(int32_t)v,
                              framebuffer_width,framebuffer_height};
    return true;
}

#define MARVEL_OPENING_SHADOW_MASK_ALPHA_U8 191u
#endif


#ifndef OPENING_ACTOR_SPRITE_H
#define OPENING_ACTOR_SPRITE_H


typedef struct { float x,y,z; } MasV3;
typedef struct {
    MqrRect source;
    MqrV2 authored_offset;
    unsigned texture_page;
} MasFrame;
typedef struct {
    const MasFrame *frames;
    size_t count;
} MasClip;
typedef struct {
    const char *texture_dir;           /* logical Animations/.../ parent */
    const char *const *texture_names;
    size_t texture_count;
    unsigned base_texture_count;
    const char *palette_stem;          /* separate logical Animations/... path */
} MasAtlasSet;
typedef enum { MAS_SIMPLE_FXB=1, MAS_INDEXED_FXB=2 } MasMaterialFamily;
/* Actual renderer binding, not guessed from asset name. The GPU consumes the
 * raw tint and diffuse; do not preapply shader ops to the sprite command. */
typedef struct {
    MasMaterialFamily family;
    uintptr_t shader, shader_data, palette_resource;
    MosRgba diffuse;
    bool point_clamp0, point_clamp1, blend_one_inv_source_alpha;
} MasMaterial;
typedef struct {
    const MasAtlasSet *set;
    const MasClip *clip;
    int frame_index, texture_variant, palette_row;
    MasV3 world, animation_offset;
    MqrV2 renderer_offset;
    float rotation, scale, priority;
    MqrColor animation_color, forced_color;
    bool flip_x, flip_y, visible, shader_palette_enabled, forced_tint;
    bool size_override;
    MqrV2 source_size_override;
    uintptr_t override_texture;
    MasMaterial material;
} MasActorView;
typedef struct {
    uintptr_t texture, palette;
    MqrRect source;
    MqrV2 position, origin;
    float raw_rotation, scale, priority, palette_v;
    unsigned effects;
    size_t frame_index, texture_index;
    MqrColor vertex_tint;
    MasMaterial material;
    bool frame_clamped, texture_fell_back;
} MasDraw;
typedef enum { MAS_BAD=-1, MAS_SKIPPED=0, MAS_EMITTED=1 } MasResult;
typedef bool (*MasResolveTexture)(void *ctx,const char *directory,
    const char *stem,uintptr_t *resource,int32_t *width,int32_t *height);
typedef bool (*MasEmitSprite)(void *ctx,const MasDraw *draw);

static inline MasResult mas_actor_sprite(const MasActorView *a,
    MasResolveTexture resolve, MasEmitSprite sprite, void *ctx)
{
    if (!a || !resolve || !sprite) return MAS_BAD;
    if (!a->visible || !a->animation_color.a) return MAS_SKIPPED;
    if (!a->set || !a->set->texture_dir || !a->set->texture_names ||
        !a->set->texture_count || !a->set->base_texture_count ||
        !a->clip || !a->clip->frames || !a->clip->count ||
        a->frame_index<0 || a->texture_variant<0 ||
        !isfinite(a->scale) || a->scale<=0.0f || !isfinite(a->rotation) ||
        !isfinite(a->priority)) return MAS_BAD;
    const MasMaterial *m=&a->material;
    bool indexed=a->shader_palette_enabled && a->set->palette_stem && a->set->palette_stem[0];
    if (!m->shader || !m->point_clamp0 || !m->blend_one_inv_source_alpha ||
        !mos_rgba_unit(m->diffuse) ||
        (indexed ? (m->family!=MAS_INDEXED_FXB || !m->point_clamp1 ||
                    !m->shader_data || !m->palette_resource) :
                   (m->family!=MAS_SIMPLE_FXB || m->palette_resource))) return MAS_BAD;
    MasDraw d = {0};
    d.material=*m;
    size_t fi = (size_t)a->frame_index;
    if (fi >= a->clip->count) { fi=a->clip->count-1; d.frame_clamped=true; }
    const MasFrame *f=&a->clip->frames[fi];
    if (f->source.w <= 0) return MAS_SKIPPED;
    if (f->source.h<=0 || f->source.x<0 || f->source.y<0 ||
        !isfinite(f->authored_offset.x) || !isfinite(f->authored_offset.y))
        return MAS_BAD;
    d.frame_index=fi;
    const MasAtlasSet *set=a->set;
    /* Widen to distinguish malformed arithmetic from actual fallback. */
    uint64_t idx=(uint64_t)(unsigned)a->texture_variant*set->base_texture_count+
                 (uint64_t)f->texture_page;
    size_t slot=0;
    if (idx<(uint64_t)set->texture_count) slot=(size_t)idx;
    if (idx!=(uint64_t)slot) d.texture_fell_back=true;
    d.texture_index=slot;
    d.source=f->source;
    if (a->size_override) {
        if (!mqr_int_in_range(trunc((double)a->source_size_override.x),&d.source.w) ||
            !mqr_int_in_range(trunc((double)a->source_size_override.y),&d.source.h) ||
            d.source.w<=0 || d.source.h<=0) return MAS_BAD;
    }
    int32_t tw,th;
    if (!set->texture_names[slot] ||
        !resolve(ctx,set->texture_dir,set->texture_names[slot],&d.texture,&tw,&th) ||
        !d.texture || tw<=0 || th<=0) return MAS_BAD;
    if (a->override_texture && a->texture_variant==0) {
        /* Need the actual replacement resource size to validate source bounds.
         * The ordinary opening actors do not use override texture; fail closed
         * rather than validate against the original atlas dimensions. */
        return MAS_BAD;
    }
    if (d.source.w>tw || d.source.h>th ||
        d.source.x>tw-d.source.w || d.source.y>th-d.source.h) return MAS_BAD;
    d.origin=(MqrV2){-f->authored_offset.x,-f->authored_offset.y};
    if (a->flip_x) { d.origin.x=(float)f->source.w-d.origin.x; d.effects|=1u; }
    if (a->flip_y) { d.origin.y=(float)f->source.h-d.origin.y; d.effects|=2u; }
    float x=a->world.x+a->animation_offset.x;
    float y=a->world.y+a->animation_offset.y;
    float z=a->world.z+a->animation_offset.z;
    d.position=(MqrV2){x+a->renderer_offset.x,(y-z)+a->renderer_offset.y};
    if (!isfinite(d.position.x) || !isfinite(d.position.y)) return MAS_BAD;
    d.raw_rotation=a->rotation; d.scale=a->scale; d.priority=a->priority;
    if (indexed) {
        int32_t pw,ph;
        if (!resolve(ctx,"Animations/",set->palette_stem,&d.palette,&pw,&ph) ||
            !d.palette || d.palette!=m->palette_resource || pw<=0 || ph<=0) return MAS_BAD;
        int row=a->palette_row;
        if (row<0 || row>=ph) row=0;
        d.palette_v=((float)row+.5f)/(float)ph;
    }
    if (!mqr_vertex_tint(a->animation_color,a->forced_tint,a->forced_color,&d.vertex_tint))
        return MAS_SKIPPED;
    return sprite(ctx,&d) ? MAS_EMITTED : MAS_BAD;
}
#endif


#ifndef OPENING_PRESENTATION_SEAM_H
#define OPENING_PRESENTATION_SEAM_H



/* Handles bind live backend state. Handles need not be actual pointers.
 * output==0 denotes backbuffer; shader identities come from actual frame. */
typedef struct {
    uintptr_t output, world, hud, wipe, shadow;
    uintptr_t output_projection, camera_projection;
    uintptr_t main_shader, main_data, hud_shader, hud_data;
    uintptr_t wipe_shader, wipe_data, alpha_mask, renderer_simple_effect;
    MqrRect alpha_mask_region;
    bool alpha_mask_invert;
} MpsTargets;
typedef struct {
    MqrFrame qr;
    MpsTargets targets;
    uint64_t epoch; /* the supplied live OpeningRuntime/render sample identity */
    uintptr_t camera;
    int active_camera_count;
    MqrRect render_view;
    bool editor, menu_paused, playfield_3d, shadows_enabled;
} MpsFrame;

typedef enum { MPS_LOOKUP_ERROR=-1, MPS_ANOTHER_SUBLAYER=0, MPS_PRIMARY=1 } MpsLookup;
typedef struct {
    MasActorView actor;
    uint64_t sampled_epoch;
    bool has_character_shell; /* true only for actual Character.Render owner */
    uint64_t role_bit;        /* distinct caller-assigned runtime identity */
} MpsPrimary;

typedef struct {
    MasActorView blob;
    uint64_t sampled_epoch;
    float x,y,z,stored_floor;
    bool visible,force_from_pit;
    uint64_t role_bit;
} MpsBlob;

typedef struct {
    uint64_t epoch;
    uintptr_t camera;
    uint64_t attempted_passes,accepted_passes;
    uint64_t primary_callbacks,blob_callbacks;
    unsigned normal_visits, flat_visits, mask_composites;
    unsigned simple_primary_callbacks, indexed_primary_callbacks;
    int fail_pass, fail_world;
    bool finished;
} MpsReceipt;


/* A logical binding denotes actual handles, not work already done.
 * false bind_target preserves inherited target; depth on Begin only. */
typedef struct {
    uintptr_t target, projection, source;
    uintptr_t shader, shader_data, alpha_mask;
    MqrRect alpha_mask_region;
    MqrV2 quad_position,quad_size;
    bool bind_target, clear, begin, depth, detach, quad_valid, alpha_mask_invert;
} MpsBinding;
typedef struct {
    uintptr_t source,destination;
    MqrV2 raw_camera_place;
    MqrColor draw_tint,spritebatch_vertex_tint;
} MpsMaskBinding;

static inline bool mps_binding(const MpsFrame *f,MqrPass op,float total_scale,MpsBinding *out)
{
    if (!f || !out) return false;
    const MpsTargets *t=&f->targets;
    MpsBinding v={0};
    switch (op) {
    case MQR_BEGIN_CAMERA_WORLD:
        v.target=t->world; v.projection=t->camera_projection; v.shader=t->renderer_simple_effect;
        v.bind_target=v.begin=v.clear=v.depth=true; break;
    case MQR_CLEAR_HUD_TARGET:
        v.target=t->hud; v.projection=t->camera_projection; v.shader=t->renderer_simple_effect;
        v.bind_target=v.begin=v.clear=true; break;
    case MQR_BEGIN_WORLD_OVERLAY:
        v.target=t->hud; v.projection=t->camera_projection; v.shader=t->renderer_simple_effect;
        v.begin=v.depth=true; break;
    case MQR_BEGIN_WORLD_DAMAGE:
    case MQR_BEGIN_CAMERA_HUD:
        v.target=t->hud; v.projection=t->camera_projection; v.shader=t->renderer_simple_effect;
        v.begin=true; break;
    case MQR_BEGIN_WIPE_TARGET:
        v.target=t->wipe; v.projection=t->camera_projection; v.shader=t->renderer_simple_effect;
        v.bind_target=v.begin=v.clear=true; break;
    case MQR_END_AND_DETACH_WIPE_TARGET:
        v.target=t->wipe; v.detach=true; break;
    case MQR_BEGIN_OUTPUT_WORLD:
        v.target=t->output; v.projection=t->output_projection; v.shader=t->main_shader;
        v.shader_data=t->main_data; v.bind_target=v.begin=v.clear=true; break;
    case MQR_BEGIN_OUTPUT_HUD:
        v.target=t->output; v.projection=t->output_projection;
        v.shader=t->hud_shader ? t->hud_shader : t->main_shader;
        v.shader_data=t->hud_shader ? t->hud_data : t->main_data; v.begin=true; break;
    case MQR_BEGIN_OUTPUT_WIPE:
        if (!t->alpha_mask) return false;
        v.target=t->output; v.projection=t->output_projection;
        v.shader=t->wipe_shader ? t->wipe_shader : t->main_shader;
        v.shader_data=t->wipe_shader ? t->wipe_data : t->main_data;
        v.alpha_mask=t->alpha_mask; v.alpha_mask_region=t->alpha_mask_region;
        v.alpha_mask_invert=t->alpha_mask_invert; v.begin=true; break;
    case MQR_DRAW_OUTPUT_WORLD:
    case MQR_DRAW_OUTPUT_HUD:
    case MQR_DRAW_OUTPUT_WIPE: {
        bool expand=op!=MQR_DRAW_OUTPUT_WORLD;
        if (!(total_scale>0.0f) || !isfinite(total_scale) ||
            f->render_view.w<=0 || f->render_view.h<=0) return false;
        if (op==MQR_DRAW_OUTPUT_WIPE && !t->alpha_mask) return false;
        v.target=t->output; v.projection=t->output_projection;
        v.source=op==MQR_DRAW_OUTPUT_WORLD ? t->world :
                 op==MQR_DRAW_OUTPUT_HUD ? t->hud : t->wipe;
        v.quad_position=(MqrV2){(float)f->render_view.x/total_scale,(float)f->render_view.y/total_scale};
        float w=(float)f->render_view.w,h=(float)f->render_view.h;
        if (expand) { w=w+total_scale-1.0f; h=h+total_scale-1.0f; }
        v.quad_size=(MqrV2){w/total_scale,h/total_scale};
        if (!isfinite(v.quad_position.x)||!isfinite(v.quad_position.y)||
            !isfinite(v.quad_size.x)||!isfinite(v.quad_size.y)) return false;
        v.quad_valid=true; break;
    }
    default: break; /* concrete scene/HUD action in current batch */
    }
    *out=v;
    return true;
}

static inline bool mps_combined_mask(const MpsFrame *f,MpsMaskBinding *out)
{
    if (!f || !out || !f->targets.world || !f->targets.shadow) return false;
    MqrColor raw={255,255,255,191},vertex;
    if (!mqr_vertex_tint(raw,false,raw,&vertex)) return false;
    *out=(MpsMaskBinding){f->targets.shadow,f->targets.world,
        {f->qr.camera_x,f->qr.camera_y},raw,vertex};
    return true;
}
typedef struct {
    /* Emits opening world list exactly in LayerList[1..] / live GO registration
     * order through mqr_insert_sublayer. It must NOT insert the shadow marker. */
    bool (*collect)(void *,const MpsFrame *,MqrQueue *,float *shadow_priority);
    /* Handle real resource bindings, nonworld layer draws and per-camera
     * HUD/Wipe/overlay state. For MQR_PLAYFIELD not called; see after_queue. */
    bool (*pass)(void *,MqrPass,const MqrPassState *,const MpsFrame *,const MpsBinding *);
    bool (*output_total_scale)(void *,uint64_t,float *);
    /* Execute stock separate CollisionLayer.Render after the outer sorted list. */
    bool (*after_queue)(void *,const MpsFrame *);
    /* Execute ForcedTint, flat, shareable mask and actual normal/other world
     * callbacks. Item SHADOW_MARKER time carries real registered priority. */
    bool (*world)(void *,MqrWorldOp,const MqrItem *,const MpsFrame *,const MpsMaskBinding *);
    /* Build existing actual main body/actual blob animator draw state for this
     * sublayer identity/epoch. An additional equipment caster stays actual
     * backend-owned work; never return a synthesized joint silhouette. */
    MpsLookup (*primary)(void *,uint64_t,uintptr_t,MpsPrimary *);
    MpsLookup (*blob)(void *,uint64_t,uintptr_t,MpsBlob *);
    bool (*character_shell)(void *,uint64_t,uintptr_t,bool before_main_sprite);
    MasResolveTexture resolve_tex;
    MasEmitSprite submit_sprite;
} MpsBackend;
typedef struct {
    const MpsBackend *backend;
    const MpsFrame *frame;
    MqrQueue *queue;
    MpsReceipt *receipt;
    void *backend_ctx;
} MpsRun;

static inline bool mps_world_result(MpsRun *r, MqrWorldOp op, bool status)
{
    if (!status && r->receipt->fail_world<0) r->receipt->fail_world=(int)op;
    return status;
}
static inline bool mps_world_dispatch(void *opaque, MqrWorldOp op,
    const MqrItem *at)
{
    MpsRun *r=opaque;
    const MpsBackend *b=r->backend;
    void *ctx=r->backend_ctx;
    uint64_t epoch=r->frame->epoch;
    if (op==MQR_DRAW_NORMAL) {
        ++r->receipt->normal_visits;
        MpsPrimary p={0};
        MpsLookup found=b->primary(ctx,epoch,at->sublayer,&p);
        if (found==MPS_LOOKUP_ERROR) return mps_world_result(r,op,false);
        if (found==MPS_PRIMARY) {
            if (p.sampled_epoch!=epoch) return mps_world_result(r,op,false);
            p.actor.priority=at->priority;
            /* Keep the actual current renderer offset supplied by primary. */
            if (p.has_character_shell &&
                (!b->character_shell || !b->character_shell(ctx,epoch,at->sublayer,true)))
                return mps_world_result(r,op,false);
            MasResult out=mas_actor_sprite(&p.actor,b->resolve_tex,b->submit_sprite,ctx);
            if (out==MAS_BAD) return mps_world_result(r,op,false);
            if (out==MAS_EMITTED) {
                r->receipt->primary_callbacks|=p.role_bit;
                if (p.actor.material.family==MAS_INDEXED_FXB) ++r->receipt->indexed_primary_callbacks;
                else ++r->receipt->simple_primary_callbacks;
            }
            if (p.has_character_shell && !b->character_shell(ctx,epoch,at->sublayer,false))
                return mps_world_result(r,op,false);
            return true;
        }
    } else if (op==MQR_DRAW_SHADOW) {
        MpsBlob shadow={0};
        MpsLookup found=b->blob(ctx,epoch,at->sublayer,&shadow);
        if (found==MPS_LOOKUP_ERROR) return mps_world_result(r,op,false);
        if (found==MPS_PRIMARY) {
            if (shadow.sampled_epoch!=epoch || shadow.blob.material.family!=MAS_SIMPLE_FXB)
                return mps_world_result(r,op,false);
            MarvelBlobProjection p;
            if (!isfinite(shadow.x) || !isfinite(shadow.y) ||
                !isfinite(shadow.z) || !isfinite(shadow.stored_floor))
                return mps_world_result(r,op,false);
            if (!marvel_opening_blob_project(shadow.x,shadow.y,shadow.z,shadow.stored_floor,
                shadow.visible,shadow.force_from_pit,r->frame->playfield_3d,&p)) return true;
            shadow.blob.world=(MasV3){p.x,p.y,0};
            shadow.blob.animation_offset=(MasV3){0,0,0};
            shadow.blob.scale=p.scale;
            shadow.blob.priority=at->priority;
            /* Keep the backend-provided current renderer offset after Push. */
            MasResult out=mas_actor_sprite(&shadow.blob,b->resolve_tex,b->submit_sprite,ctx);
            if (out==MAS_BAD) return mps_world_result(r,op,false);
            if (out==MAS_EMITTED) r->receipt->blob_callbacks|=shadow.role_bit;
            return true;
        }
    } else if (op==MQR_DRAW_FLAT) {
        ++r->receipt->flat_visits;
    }
    MpsMaskBinding mb;
    const MpsMaskBinding *mask=NULL;
    if (op==MQR_COMPOSITE_SHADOW_TARGET) {
        if (!mps_combined_mask(r->frame,&mb)) return mps_world_result(r,op,false);
        mask=&mb;
    }
    if (!b->world(ctx,op,at,r->frame,mask)) return mps_world_result(r,op,false);
    if (mask) ++r->receipt->mask_composites;
    return true;
}
static inline bool mps_pass_dispatch(void *opaque, MqrPass op, const MqrPassState *pass)
{
    MpsRun *r=opaque;
    MpsReceipt *log=r->receipt;
    if ((unsigned)op >= 64) return false;
    uint64_t bit=UINT64_C(1)<<(unsigned)op;
    log->attempted_passes|=bit;
    bool ok;
    if (op==MQR_PLAYFIELD) {
        float priority;
        r->queue->used=0;
        ok=r->backend->collect(r->backend_ctx,r->frame,r->queue,&priority) &&
            mqr_insert_shadow(r->queue,priority) && mqr_sort(r->queue) &&
            mqr_emit_queue(r->queue,r->frame->shadows_enabled,false,
                r->frame->targets.shadow!=0,mps_world_dispatch,r) &&
            r->backend->after_queue(r->backend_ctx,r->frame);
    } else {
        MpsBinding binding;
        float total_scale=0;
        bool draw=op==MQR_DRAW_OUTPUT_WORLD || op==MQR_DRAW_OUTPUT_HUD || op==MQR_DRAW_OUTPUT_WIPE;
        ok=(!draw || r->backend->output_total_scale(r->backend_ctx,r->frame->epoch,&total_scale)) &&
            mps_binding(r->frame,op,total_scale,&binding) &&
            r->backend->pass(r->backend_ctx,op,pass,r->frame,&binding);
    }
    if (ok) log->accepted_passes|=bit;
    else if (log->fail_pass<0) log->fail_pass=(int)op;
    return ok;
}
/* No synthetic context fallback. Check after obtaining one coherent real
 * frame. bool success is accepted backend calls, not visual/hardware parity. */
static inline bool mps_render_solo(const MpsFrame *f,const MpsBackend *b,
    MqrQueue *q,void *ctx,MpsReceipt *receipt)
{
    if (!receipt) return false;
    *receipt=(MpsReceipt){.fail_pass=-1,.fail_world=-1};
    if (!f || !b || !q || !q->items || !q->capacity ||
        !b->collect || !b->pass || !b->output_total_scale || !b->after_queue || !b->world ||
        !b->primary || !b->blob || !b->resolve_tex || !b->submit_sprite ||
        f->editor || f->menu_paused || f->active_camera_count!=1 || !f->camera ||
        !f->playfield_3d) return false;
    const MpsTargets *t=&f->targets;
    uintptr_t surfaces[]={t->world,t->hud,t->wipe,t->shadow};
    if (!t->world || !t->hud || !t->wipe || !t->camera_projection ||
        !t->output_projection || !t->main_shader || !t->main_data || !t->renderer_simple_effect ||
        (t->hud_shader && !t->hud_data) || (t->wipe_shader && !t->wipe_data))
        return false;
    for (size_t i=0;i<sizeof surfaces/sizeof surfaces[0];++i) {
        if (!surfaces[i]) continue;
        if (surfaces[i]==t->output) return false;
        for (size_t j=0;j<i;++j) if (surfaces[j]==surfaces[i]) return false;
    }
    receipt->epoch=f->epoch;
    receipt->camera=f->camera;
    MpsRun r={b,f,q,receipt,ctx};
    MqrFrame layout=f->qr;
    layout.has_alpha_mask=t->alpha_mask!=0;
    receipt->finished=mqr_emit_one_active_camera(layout,mps_pass_dispatch,&r);
    return receipt->finished;
}
#endif

#endif
