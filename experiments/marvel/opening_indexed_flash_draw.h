#ifndef OPENING_INDEXED_FLASH_DRAW_H
#define OPENING_INDEXED_FLASH_DRAW_H
#include "opening_catalog_sprite_bind.h"
#include "opening_nxdk_shader_admission.h"

typedef enum { MIF_FLASH,MIF_TRAIL,MIF_ALPHA_BLEND } MifMode;
typedef struct {
    McsTexture palette;
    unsigned row;
    float row_center;
    float mode_uniform;
    MifMode mode;
    McsColor color;
} MifUniforms;
typedef struct {
    uint64_t epoch;
    bool noneditor,should_render_animator,on_screen,visible_and_rendered;
    bool active,has_effective_color; /* exact current FX state, active gap can skip */
    bool actual_indexed_flash_installed; /* actual shader/material identity only */
    MifMode mode;
    McsColor color;
} MifSelected;
typedef struct {
    void *ctx;
    McsOps resolved; /* actual atlas + palette resolvers, do not push ordinary Indexed */
    bool (*push_real_indexed_flash)(void *,const MifUniforms *);
    bool (*draw_under_real_flash)(void *,const McsDraw *);
    bool (*pop_preserving_target)(void *);
} MifOps;
typedef struct { const MifOps *o; } MifDraw;
static inline bool mif_atlas(void *ctx,MarvelCookedBytes dir,MarvelCookedBytes file,McsTexture *out)
{
    const MifOps *o=((MifDraw *)ctx)->o;
    return o->resolved.resolve_atlas&&o->resolved.resolve_atlas(o->resolved.ctx,dir,file,out);
}
static inline bool mif_draw(void *ctx,const McsDraw *d)
{
    const MifOps *o=((MifDraw *)ctx)->o;
    /* Descriptor uses MCS_SIMPLE solely because normal palette is suppressed.
     * Actual active material is INDEXED_FLASH, never dispatch Simple instead. */
    return d->program==MCS_SIMPLE&&d->role==MCS_BODY&&o->draw_under_real_flash(o->ctx,d);
}
/* Owns this one explicit post-primary redraw. Callback is responsible for
 * actual no-clear push/current target+projection+depth+offset semantics.
 * The receiver keeps exact Character order around this scope. */
static inline McsDrawResult mif_after_body(const McsAnimatorView *v,const MifSelected *sel,
    const MifOps *o,uint64_t epoch)
{
    if (!v||!sel||!o||!epoch||sel->epoch!=epoch||v->sampled_epoch!=epoch||v->role!=MCS_BODY)
        return MCS_ERROR;
    if (!sel->noneditor||!sel->should_render_animator||!sel->on_screen||
        !sel->visible_and_rendered||!sel->active||!sel->has_effective_color)
        return MCS_SKIPPED;
    if (!sel->actual_indexed_flash_installed||sel->mode<MIF_FLASH||sel->mode>MIF_ALPHA_BLEND||
        !v->palette_enabled||!v->actual_indexed_data_bound||!v->catalog||
        !v->catalog->meta.shader_palette.size||v->effective_palette_row<0||
        !o->resolved.resolve_palette||!o->push_real_indexed_flash||
        !o->draw_under_real_flash||!o->pop_preserving_target) return MCS_ERROR;
    McsTexture p={0};
    if (!o->resolved.resolve_palette(o->resolved.ctx,v->catalog->meta.shader_palette,&p)||
        !p.native||!p.width||(unsigned)v->effective_palette_row>=p.height) return MCS_ERROR;
    MifUniforms u={p,(unsigned)v->effective_palette_row,
        ((float)v->effective_palette_row+.5f)/(float)p.height,
        (float)sel->mode/2.f,sel->mode,sel->color};
    if (!o->push_real_indexed_flash(o->ctx,&u)) return MCS_ERROR;
    McsAnimatorView redraw=*v;
    redraw.palette_enabled=false;
    redraw.actual_live_shader_supported=true; /* only after the real effect push admitted it */
    MifDraw bridge={o};
    const McsOps draw={.ctx=&bridge,.resolve_atlas=mif_atlas,.draw_vector_sprite=mif_draw};
    McsDrawResult result=mcs_submit_catalog_sprite(&redraw,epoch,&draw);
    if (!o->pop_preserving_target(o->ctx)) result=MCS_ERROR;
    return result;
}

/* Mathematical fragment reference with explicit instruction precision policy
 * for MAD/LRP. Not a physical Kelvin or bit-identical FNA qualification. */
typedef struct {
    void *ctx;
    float (*mad)(void *,float a,float b,float c);
    float (*lrp)(void *,float weight,float b,float c);
} MifArithmetic;
static inline float mif_add(float a,float b) { const volatile float x=a+b;return x; }
static inline float mif_mul(float a,float b) { const volatile float x=a*b;return x; }
static inline MnxsFragmentResult mif_fragment(void *ctx,MnxsStockPointFetch fetch,
    const MifArithmetic *x,uintptr_t atlas,const MifUniforms *u,
    float au,float av,MnxsRgba vertex,MnxsRgba *out)
{
    if (!fetch||!x||!x->mad||!x->lrp||!atlas||!u||!out||
        !u->palette.native||!u->palette.height||u->row>=u->palette.height||
        u->mode<MIF_FLASH||u->mode>MIF_ALPHA_BLEND||
        u->mode_uniform!=(float)u->mode/2.f||
        u->row_center!=((float)u->row+.5f)/(float)u->palette.height)
        return MNXS_FRAGMENT_UNSUPPORTED;
    MnxsRgba a,p;
    if (!fetch(ctx,atlas,au,av,&a)||!isfinite(a.r)||
        !fetch(ctx,u->palette.native,mif_add(a.r,.0015f),u->row_center,&p))
        return MNXS_FRAGMENT_UNSUPPORTED;
    MnxsRgba base={mif_mul(p.r,vertex.r),mif_mul(p.g,vertex.g),
                   mif_mul(p.b,vertex.b),mif_mul(p.a,vertex.a)};
    const float gate=x->mad(x->ctx,p.a,vertex.a,-.0015f);
    if (!isfinite(gate)||!isfinite(base.r)||!isfinite(base.g)||!isfinite(base.b)||
        !isfinite(base.a)) return MNXS_FRAGMENT_UNSUPPORTED;
    if (gate<0.f) return MNXS_FRAGMENT_DISCARD;
    if (-base.a>=0.f) { *out=base;return MNXS_FRAGMENT_SURVIVE; }
    const float gb=x->mad(x->ctx,p.g,vertex.g,-base.b);
    const float lo=fminf(gb>=0.f?base.b:base.g,base.r);
    const float hi=fmaxf(base.r,gb>=0.f?base.g:base.b);
    const float mid_sum=mif_add(lo,hi);
    const float tint[3]={u->color.r/255.f,u->color.g/255.f,u->color.b/255.f};
    const float alpha=u->color.a/255.f;
    const float weights[3]={.2f,.02f,.2f};
    const float rgb[3]={base.r,base.g,base.b};
    float dst[3];
    for (unsigned i=0;i<3;++i) {
        float under=rgb[i],over;
        switch (u->mode) {
        case MIF_FLASH:
            over=fminf(x->mad(x->ctx,mid_sum,.5f,tint[i]),1.f); break;
        case MIF_TRAIL: {
            const float t=x->mad(x->ctx,mif_add(tint[i],-.5f),-2.f,1.f);
            const float screen=x->mad(x->ctx,mif_add(-hi,1.f),-t,1.f);
            const float mul=mif_mul(mif_add(hi,hi),tint[i]);
            over=fminf(mif_add(.5f,-tint[i])>=0.f?mul:screen,1.f);
            under=mif_mul(over,weights[i]); break;
        }
        case MIF_ALPHA_BLEND: over=tint[i];break;
        default:return MNXS_FRAGMENT_UNSUPPORTED;
        }
        dst[i]=x->lrp(x->ctx,alpha,over,under);
        if (!isfinite(dst[i])) return MNXS_FRAGMENT_UNSUPPORTED;
    }
    *out=(MnxsRgba){dst[0],dst[1],dst[2],base.a};return MNXS_FRAGMENT_SURVIVE;
}
#endif
