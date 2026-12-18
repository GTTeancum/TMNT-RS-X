#ifndef OPENING_NXDK_SUBMIT_SUBSTRATE_H
#define OPENING_NXDK_SUBMIT_SUBSTRATE_H
#include "opening_scene_submit.h"
#include <pbkit/pbkit.h>
#include <stdint.h>
#include <math.h>
#include <string.h>

enum { MNX_MAX_PITCH=65535, MNX_MAX_LOGICAL_AXIS=4096 };
typedef struct {
    uint32_t dma_handle,dma_offset;
    uint32_t physical_begin,byte_extent;
    unsigned pitch;
} MnxPlane;
typedef struct {
    uintptr_t identity;
    unsigned width,height;
    MnxPlane color,zeta; /* validated registered DMA contexts; RGBA8 / Z24S8 pitch */
    bool resident_registered_and_coherent; /* provider attestation, never default */
} MnxTarget;
typedef struct { float x,y,z,r,g,b,a,u,v; } MnxVertex;
typedef enum { MNX_SIMPLE_EXACT,MNX_INDEXED_EXACT,MNX_UNKNOWN } MnxMaterial;
typedef struct {
    uintptr_t atlas,palette;
    MnxMaterial program;
    int32_t palette_row;
    unsigned palette_height;
    float palette_v;
    /* Certified implementation must honor normalized atlas UV, dependent
     * palette RED U/row V and postmodulation alpha cutoff where applicable. */
    bool exact_material_admitted;
    unsigned texcoord_vertex_slot; /* real installed vertex-program input, >3 */
} MnxDrawState;
typedef struct {
    void *ctx;
    /* Strict production FIFO capacity/ordering guard: fails before exceeding
     * current pushbuffer space; does not wrap live submissions. */
    bool (*reserve_words)(void *,size_t);
    /* Installed original equivalent must bind the target's logical viewport,
     * vertex projection/raster/point centers and actual texture/unit state.
     * Bind transitions via backend's validated coherence before source usage. */
    bool (*observe_draw_state)(void *,uintptr_t atlas,MnxMaterial,int32_t row,
                               uintptr_t palette,float palette_v,MnxDrawState *);
    bool (*source_read_after_write)(void *,uintptr_t sampled_surface);
    bool (*viewport_and_projection)(void *,const MnxTarget *,MosRect,uintptr_t);
} MnxBackend;

static inline bool mnx_plane(const MnxPlane *p,unsigned w,unsigned h)
{
    if (!p->dma_handle||!p->byte_extent||p->pitch<4u*w||p->pitch>MNX_MAX_PITCH||
        (p->pitch&63u)||(p->dma_offset&63u)||(p->physical_begin&63u)) return false;
    uint64_t last=(uint64_t)(h-1)*p->pitch+4ull*w;
    return last<=p->byte_extent&&(uint64_t)p->physical_begin+p->byte_extent<=0x04000000ull;
}
static inline bool mnx_disjoint(const MnxPlane *a,const MnxPlane *b)
{
    return (uint64_t)a->physical_begin+a->byte_extent<=b->physical_begin ||
           (uint64_t)b->physical_begin+b->byte_extent<=a->physical_begin;
}
static inline bool mnx_valid_target(const MnxTarget *t)
{
    return t&&t->identity&&t->resident_registered_and_coherent&&
        t->width&&t->height&&t->width<=MNX_MAX_LOGICAL_AXIS&&t->height<=MNX_MAX_LOGICAL_AXIS&&
        mnx_plane(&t->color,t->width,t->height)&&mnx_plane(&t->zeta,t->width,t->height)&&
        mnx_disjoint(&t->color,&t->zeta);
}
static inline bool mnx_check_targets(const MnxTarget *a,size_t n)
{
    if (!a||!n||n>8) return false;
    for (size_t i=0;i<n;++i) {
        if (!mnx_valid_target(a+i)) return false;
        for (size_t j=0;j<i;++j) {
            if (a[i].identity==a[j].identity||!mnx_disjoint(&a[i].color,&a[j].color)||
                !mnx_disjoint(&a[i].color,&a[j].zeta)||!mnx_disjoint(&a[i].zeta,&a[j].color)||
                !mnx_disjoint(&a[i].zeta,&a[j].zeta)) return false;
        }
    }
    return true;
}
/* Raw hardware target command block: only for resource-provider-verified
 * DMA registrations and linear A8R8G8B8 / Z24S8. Does not allocate or clear. */
static inline bool mnx_bind_linear(const MnxBackend *b,const MnxTarget *t,
    MosRect viewport,uintptr_t projection)
{
    if (!b||!b->reserve_words||!b->viewport_and_projection||!projection||
        !mnx_valid_target(t)||viewport.x<0||viewport.y<0||viewport.w<=0||viewport.h<=0||
        (uint64_t)(unsigned)viewport.x+(unsigned)viewport.w>t->width||
        (uint64_t)(unsigned)viewport.y+(unsigned)viewport.h>t->height||
        !b->reserve_words(b->ctx,20)) return false;
    uint32_t *p=pb_begin();
    p=pb_push1(p,NV097_WAIT_FOR_IDLE,0);
    p=pb_push1(p,NV097_SET_CONTEXT_DMA_COLOR,t->color.dma_handle);
    p=pb_push1(p,NV097_SET_CONTEXT_DMA_ZETA,t->zeta.dma_handle);
    p=pb_push2(p,NV097_SET_SURFACE_CLIP_HORIZONTAL,t->width<<16,t->height<<16);
    uint32_t format=NV097_SET_SURFACE_FORMAT_COLOR_LE_A8R8G8B8|
        (NV097_SET_SURFACE_FORMAT_ZETA_Z24S8<<4)|(NV097_SET_SURFACE_FORMAT_TYPE_PITCH<<8);
    p=pb_push1(p,NV097_SET_SURFACE_FORMAT,format);
    p=pb_push1(p,NV097_SET_SURFACE_PITCH,(t->zeta.pitch<<16)|t->color.pitch);
    p=pb_push1(p,NV097_SET_SURFACE_COLOR_OFFSET,t->color.dma_offset);
    p=pb_push1(p,NV097_SET_SURFACE_ZETA_OFFSET,t->zeta.dma_offset);
    p=pb_push1(p,NV097_SET_COMPRESS_ZBUFFER_EN,0); /* admitted linear zeta */
    pb_end(p);
    return b->viewport_and_projection(b->ctx,t,viewport,projection);
}
static inline uint32_t mnx_argb(McsColor c)
{ return ((uint32_t)c.a<<24)|((uint32_t)c.r<<16)|((uint32_t)c.g<<8)|c.b; }
/* Caller has already bound this target (identity must be the exact active
 * GPU state); no-clear restores never invoke this block. */
static inline bool mnx_clear_bound(const MnxBackend *b,const MnxTarget *t,
    McsColor c,bool color,bool z_and_stencil)
{
    if (!b||!b->reserve_words||!mnx_valid_target(t)||(!color&&!z_and_stencil)||
        !b->reserve_words(b->ctx,10)) return false;
    uint32_t *p=pb_begin();
    p=pb_push2(p,NV097_SET_CLEAR_RECT_HORIZONTAL,(t->width-1)<<16,(t->height-1)<<16);
    p=pb_push1(p,NV097_SET_ZSTENCIL_CLEAR_VALUE,0xffffff00u);
    p=pb_push1(p,NV097_SET_COLOR_CLEAR_VALUE,mnx_argb(c));
    p=pb_push1(p,NV097_CLEAR_SURFACE,(color?NV097_CLEAR_SURFACE_COLOR:0)|
        (z_and_stencil?(NV097_CLEAR_SURFACE_Z|NV097_CLEAR_SURFACE_STENCIL):0));
    pb_end(p); return true;
}
/* Do not configure hardware ALPHA_REF here: cutoff is part of actual
 * admitted program, never a substitute guessed from the float threshold. */
static inline bool mnx_stock_fixed(const MnxBackend *b,bool depth,unsigned texture_stages)
{
    if (!b||!b->reserve_words||texture_stages<1||texture_stages>2||
        !b->reserve_words(b->ctx,18+4*texture_stages)) return false;
    uint32_t *p=pb_begin();
    p=pb_push1(p,NV097_SET_BLEND_ENABLE,1);
    p=pb_push1(p,NV097_SET_BLEND_FUNC_SFACTOR,NV097_SET_BLEND_FUNC_SFACTOR_V_ONE);
    p=pb_push1(p,NV097_SET_BLEND_FUNC_DFACTOR,NV097_SET_BLEND_FUNC_DFACTOR_V_ONE_MINUS_SRC_ALPHA);
    p=pb_push1(p,NV097_SET_BLEND_EQUATION,NV097_SET_BLEND_EQUATION_V_FUNC_ADD);
    p=pb_push1(p,NV097_SET_DEPTH_TEST_ENABLE,depth?1u:0u);
    p=pb_push1(p,NV097_SET_DEPTH_MASK,depth?1u:0u);
    p=pb_push1(p,NV097_SET_DEPTH_FUNC,NV097_SET_DEPTH_FUNC_V_LEQUAL);
    p=pb_push1(p,NV097_SET_STENCIL_TEST_ENABLE,0);
    p=pb_push1(p,NV097_SET_COLOR_MASK,
        NV097_SET_COLOR_MASK_RED_WRITE_ENABLE|NV097_SET_COLOR_MASK_GREEN_WRITE_ENABLE|
        NV097_SET_COLOR_MASK_BLUE_WRITE_ENABLE|NV097_SET_COLOR_MASK_ALPHA_WRITE_ENABLE);
    for (unsigned i=0;i<texture_stages;++i) {
        unsigned off=0x40*i;
        const unsigned clamp_edge_xyz=3u|(3u<<8)|(3u<<16);
        const unsigned point_box_lod0=(1u<<16)|(1u<<24);
        p=pb_push1(p,NV097_SET_TEXTURE_ADDRESS+off,clamp_edge_xyz);
        p=pb_push1(p,NV097_SET_TEXTURE_FILTER+off,point_box_lod0);
    }
    pb_end(p); return true;
}
static inline McsColor mnx_renderer_vertex_color(McsColor c,MosTint tint)
{
    if (tint.enabled) { c.r=tint.rgba.r; c.g=tint.rgba.g; c.b=tint.rgba.b; }
    if (c.a!=255) {
        float a=(float)c.a/255.0f;
        c.r=(uint8_t)((float)c.r*a); c.g=(uint8_t)((float)c.g*a);
        c.b=(uint8_t)((float)c.b*a); c.a=(uint8_t)((float)c.a*a);
    }
    return c;
}
static inline double mnx_round_even(double x)
{
    double f=floor(x), frac=x-f;
    if (frac<.5) return f;
    return frac>.5||fmod(f,2.0)!=0.0 ? f+1.0 : f;
}
/* Geometry only. This is the original SpriteBatch winding and semantic UV,
 * not an Xbox claim about final device-space rasterization or texture cache. */
static inline bool mnx_sprite_quad(const McsDraw *d,float renderer_x,float renderer_y,
    MosTint forced,MnxVertex out[6])
{
    if (!d||!out||!mcs_rect_fits_texture(d->source,d->atlas)||d->sprite_effects>3||
        !isfinite(d->anchor_x+renderer_x)||!isfinite(d->anchor_y+renderer_y)||
        !isfinite(d->scale)||!isfinite(d->rotation)||!isfinite(d->priority)||
        !isfinite(d->origin_x)||!isfinite(d->origin_y)) return false;
    float x=d->anchor_x+renderer_x,y=d->anchor_y+renderer_y;
    float w=(float)d->source.w,h=(float)d->source.h;
    float destw=w*d->scale,desth=h*d->scale;
    float tw=(float)d->atlas.width,th=(float)d->atlas.height;
    float u=(float)d->source.x/tw,v=(float)d->source.y/th;
    float uw=w/tw,vh=h/th;
    /* FNA divides by normalized source extent and atlas extent separately. */
    float norm_ox=(d->origin_x/uw)/tw,norm_oy=(d->origin_y/vh)/th;
    float sin_r=(float)sin((double)d->rotation),cos_r=(float)cos((double)d->rotation);
    McsColor col=mnx_renderer_vertex_color(d->raw_anim_color,forced);
    static const unsigned tri[6]={0,1,2,3,2,1};
    for (unsigned i=0;i<6;++i) {
        unsigned j=tri[i],uv=j^d->sprite_effects;
        float p=((float)(j&1)-norm_ox)*destw,q=((float)((j>>1)&1)-norm_oy)*desth;
        out[i]=(MnxVertex){
            -sin_r*q+cos_r*p+x,cos_r*q+sin_r*p+y,d->priority,
            (float)col.r/255,(float)col.g/255,(float)col.b/255,(float)col.a/255,
            (float)(uv&1)*uw+u,(float)((uv>>1)&1)*vh+v
        };
        if (!isfinite(out[i].x)||!isfinite(out[i].y)) return false;
    }
    return true;
}
/* Successful call emits just one audited bounded TRIANGLES packet for a known
 * active material and vertex program. Later performance should use a real
 * contiguous GPU vertex ring and batch adjacent matrices/material states.
 * Never reorder by texture or reset/wrap pbkit in the middle of the frame. */
static inline bool mnx_inline_2d(const MnxBackend *b,const MnxDrawState *s,
    const MnxVertex v[6])
{
    if (!b||!s||!v||!b->reserve_words||!s->exact_material_admitted||!s->atlas||
        (s->program!=MNX_SIMPLE_EXACT&&s->program!=MNX_INDEXED_EXACT)||
        s->texcoord_vertex_slot<=3||s->texcoord_vertex_slot>=16||
        !b->reserve_words(b->ctx,76)) return false;
    for (unsigned i=0;i<6;++i) {
        if (!isfinite(v[i].x)||!isfinite(v[i].y)||!isfinite(v[i].z)||!isfinite(v[i].u)||
            !isfinite(v[i].v)||!isfinite(v[i].r)||!isfinite(v[i].g)||
            !isfinite(v[i].b)||!isfinite(v[i].a)) return false;
    }
    uint32_t *p=pb_begin();
    pb_push(p++,NV097_SET_VERTEX_DATA_ARRAY_FORMAT,16);
    for (unsigned i=0;i<16;++i) {
        unsigned count=i==0?3u:i==3?4u:i==s->texcoord_vertex_slot?2u:0u;
        *p++=NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE_F|(count<<4);
    }
    p=pb_push1(p,NV097_SET_BEGIN_END,NV097_SET_BEGIN_END_OP_TRIANGLES);
    pb_push(p++,NV2A_SUPPRESS_COMMAND_INCREMENT(NV097_INLINE_ARRAY),54);
    for (unsigned i=0;i<6;++i) {
        const float nine[9]={v[i].x,v[i].y,v[i].z,v[i].r,v[i].g,v[i].b,v[i].a,v[i].u,v[i].v};
        memcpy(p,nine,sizeof nine); p+=9;
    }
    p=pb_push1(p,NV097_SET_BEGIN_END,NV097_SET_BEGIN_END_OP_END);
    pb_end(p); return true;
}
/* Connector for the existing catalog command. Provider must bind verified
 * state at the exact active target/viewport/projection before the packet.
 * Palette is zero for Simple; backend must not make up unverified shaders. */
static inline bool mnx_submit_catalog_body(const MnxBackend *b,const McsDraw *d,
    float sticky_x,float sticky_y,MosTint tint,bool depth,
    uintptr_t palette,int32_t row,unsigned palette_height)
{
    if (!b||!d||!b->observe_draw_state) return false;
    if (!d->raw_anim_color.a) return true; /* stock renderer alpha0 gate */
    if (d->program!=MCS_SIMPLE&&d->program!=MCS_INDEXED) return false;
    bool indexed=d->program==MCS_INDEXED;
    if (indexed&&(!palette||row<0||(unsigned)row>=palette_height)) return false;
    if (!indexed&&palette) return false;
    float v=indexed?((float)row+.5f)/(float)palette_height:0.0f;
    MnxMaterial program=indexed?MNX_INDEXED_EXACT:MNX_SIMPLE_EXACT;
    MnxVertex vertices[6];
    if (!mnx_sprite_quad(d,sticky_x,sticky_y,tint,vertices)) return false;
    MnxDrawState actual;
    if (!b->observe_draw_state(b->ctx,d->atlas.native,program,row,palette,v,&actual)||
        !actual.exact_material_admitted||actual.program!=program||
        actual.atlas!=d->atlas.native||
        (indexed&&(actual.palette!=palette||actual.palette_row!=row||
        actual.palette_v!=v||actual.palette_height!=palette_height))) return false;
    return mnx_stock_fixed(b,depth,indexed?2u:1u)&&mnx_inline_2d(b,&actual,vertices);
}
static inline bool mnx_quad_rect(McsTexture backing,MarvelCookedRect source,
    MosQuad q,float sticky_x,float sticky_y,float raw_priority,McsColor tint,
    MosTint forced,MnxVertex out[6])
{
    if (!out||!mcs_rect_fits_texture(source,backing)||
        !isfinite(q.x+sticky_x)||!isfinite(q.y+sticky_y)||
        !isfinite(q.w)||!isfinite(q.h)||!isfinite(raw_priority)||
        trunc((double)q.w)<=0||trunc((double)q.h)<=0) return false;
    float x=(float)mnx_round_even((double)(q.x+sticky_x));
    float y=(float)mnx_round_even((double)(q.y+sticky_y));
    float w=truncf(q.w),h=truncf(q.h);
    float bw=(float)backing.width,bh=(float)backing.height;
    float u=(float)source.x/bw,v=(float)source.y/bh;
    float uw=(float)source.w/bw,vh=(float)source.h/bh;
    McsColor c=mnx_renderer_vertex_color(tint,forced);
    static const unsigned tri[6]={0,1,2,3,2,1};
    for (unsigned i=0;i<6;++i) {
        unsigned j=tri[i];
        out[i]=(MnxVertex){x+(float)(j&1)*w,y+(float)((j>>1)&1)*h,raw_priority,
            (float)c.r/255,(float)c.g/255,(float)c.b/255,(float)c.a/255,
            (float)(j&1)*uw+u,(float)((j>>1)&1)*vh+v};
        if (!isfinite(out[i].x)||!isfinite(out[i].y)) return false;
    }
    return true;
}
#endif
