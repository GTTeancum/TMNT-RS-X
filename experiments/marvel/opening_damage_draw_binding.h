#ifndef OPENING_DAMAGE_DRAW_BINDING_H
#define OPENING_DAMAGE_DRAW_BINDING_H
#include "opening_scene_submit.h"
#include "opening_glyph_window.h"

typedef enum { MFD_ANALYTIC_REFERENCE=1,MFD_EXACT=2 } MfdMode;
typedef struct {
    uint64_t epoch,submission;
    uintptr_t hud_target,active_target,projection,simple_shader,diffuse_data;
    MosRect viewport,scissor;
    bool clip_scissor,depth,ordinary_damage_begin,normal_paris_font;
    bool window_sampling_qualified;
    float offset_x,offset_y;
    MosTint forced_tint,forced_text_color;
} MfdState;
typedef struct {
    const MfgFont *font;
    const MfgPlan *plan;
    const MfgPage *actual_pages; /* two immutable parsed, identity-resolved sidecars */
    uintptr_t native_font_id; /* actual FontManager identity, not mapped UI label */
    uint64_t epoch;
} MfdFont;
typedef struct {
    uintptr_t backing,source_page;
    uint64_t source_epoch,pin_until_submission;
    MfgRect window;
    bool semantic_window_ready; /* includes no alias & actual readable transition */
    bool exact;                 /* effective profile attestation, not inferred */
} MfdLease;
typedef struct { float x,y,z,u,v; McsColor color; } MfdVertex;
typedef struct {
    uintptr_t font_id;
    uint16_t key;
    enum MfgLayer layer;
    MfgWindow logical_window;
    MfgRect emitted_rect;
    MfdLease lease;
    MfdState state;
    MfdVertex corner[4]; /* TL/TR/BL/BR, SpriteBatch 0,1,2,3,2,1 */
} MfdQuad;
typedef struct {
    void *ctx; MfdMode mode;
    bool (*active_state)(void *,MfdState *);
    bool (*mounted_font)(void *,const char *,MfdFont *);
    /* No upload/fallback on draw: gets and pins already available source. */
    bool (*pin_window)(void *,const MfgWindow *,const MfdState *,MfdLease *);
    /* Accept only actual active Simple Color/PointClamp/AlphaBlend drawing,
     * exact bitmap coordinates and state. No hidden shader substitution. */
    bool (*submit_quad)(void *,const MfdQuad *);
} MfdOps;
typedef struct { const MfdOps *ops; MfdState s; MfdFont f; } MfdRun;

static inline bool mfd_rect_eq(MfgRect a,MfgRect b)
{ return a.x==b.x&&a.y==b.y&&a.w==b.w&&a.h==b.h; }
static inline bool mfd_rect_contains(MfgRect big,MfgRect small)
{
    return big.x>=0&&big.y>=0&&big.w>0&&big.h>0&&small.w>0&&small.h>0&&
        small.x>=big.x&&small.y>=big.y&&
        (int64_t)small.x+small.w<=(int64_t)big.x+big.w&&
        (int64_t)small.y+small.h<=(int64_t)big.y+big.h;
}
static inline McsColor mfd_vertex_color(MhdColor raw,MosTint tint)
{
    McsColor c={raw.r,raw.g,raw.b,raw.a};
    if (tint.enabled) { c.r=tint.rgba.r;c.g=tint.rgba.g;c.b=tint.rgba.b; }
    if (c.a!=255) {
        float a=(float)c.a/255.0f;
        c.r=(uint8_t)((float)c.r*a);c.g=(uint8_t)((float)c.g*a);
        c.b=(uint8_t)((float)c.b*a);c.a=(uint8_t)((float)c.a*a);
    }
    return c;
}
/* This helper never selects the texel or adds a half texel; caller samples
 * logical atlas first using the actual point profile. Call per covered pixel
 * in CPU reference or an equivalently proven backend. */
static inline bool mfd_local_texel(const MfgWindow *w,uint32_t x,uint32_t y,
    uint32_t *local_x,uint32_t *local_y)
{
    if (!w||!local_x||!local_y||x>=w->logical_width||y>=w->logical_height||
        !mfd_rect_contains(w->window,(MfgRect){(int32_t)x,(int32_t)y,1,1})) return false;
    *local_x=x-(unsigned)w->window.x;*local_y=y-(unsigned)w->window.y;return true;
}
static inline bool mfd_window_valid(const MfgWindow *w,const MfgPage *page,
    const MfgPlan *plan,MfgRect exact)
{
    if (!w||!page||!plan||!mfg_page(page)||w->id!=page->id||w->epoch!=page->epoch||
        w->logical_width!=page->xnb.width||w->logical_height!=page->xnb.height||
        !mfd_rect_eq(w->authored,exact)||!mfd_rect_contains(w->window,exact)||
        !mfd_rect_contains((MfgRect){0,0,(int32_t)w->logical_width,(int32_t)w->logical_height},w->window))
        return false;
    const uint32_t row=4u*w->logical_width;
    const uint64_t first=(uint64_t)page->xnb.mip[0].offset+
        (uint64_t)(unsigned)w->window.y*row+4u*(unsigned)w->window.x;
    return w->source_stride==row&&first==w->source_start&&
        w->pitch>=4u*(unsigned)w->window.w&&
        w->bytes==(uint64_t)w->pitch*(unsigned)w->window.h&&
        w->offset<=plan->bytes&&w->bytes<=plan->bytes-w->offset;
}
static inline bool mfd_glyph(void *ctx,uint16_t key,enum MfgLayer layer,MfgPlane plane,
    float x,float y,MhdColor raw)
{
    MfdRun *r=ctx; const MfdOps *o=r->ops; const MfgPlan *plan=r->f.plan;
    if (layer!=MFG_MAIN&&layer!=MFG_EDGE) return false; /* no gradient for this route */
    const MfgGlyph *g=mfg_key(r->f.font,key);
    if (!g||plane.page<0||plane.page>=MFG_PAGES||!isfinite(x)||!isfinite(y)) return false;
    const MfgPlane stock=g->plane[layer];
    if (stock.page!=plane.page||!mfd_rect_contains(stock.r,plane.r)) return false;
    if (!mfd_rect_eq(stock.r,plane.r)) {
        if (layer!=MFG_EDGE||raw.a==255||stock.r.x<0||stock.r.x>=MXT_XNB_MAX_AXIS||
            stock.r.w<2||stock.r.w>MXT_XNB_MAX_AXIS||
            !mfd_rect_eq(plane.r,(MfgRect){stock.r.x+1,stock.r.y,stock.r.w-1,stock.r.h}))
            return false;
    }
    if (!raw.a) return true; /* raw zero skips before terminal modulation */
    const MfgPage *pg=&r->f.actual_pages[plane.page];
    const MfgWindow *window=NULL;
    for (unsigned i=0;i<plan->n;++i) if (plan->window[i].key==key&&plan->window[i].layer==layer) {
        if (window) return false;
        window=plan->window+i;
    }
    if (!mfd_window_valid(window,pg,plan,stock.r)) return false;
    MfdLease lease={0};
    if (!o->pin_window(o->ctx,window,&r->s,&lease)||!lease.backing||!lease.semantic_window_ready||
        lease.backing==r->s.active_target||lease.source_page!=window->id||
        lease.source_epoch!=window->epoch||!mfd_rect_eq(lease.window,window->window)||
        lease.pin_until_submission<r->s.submission||
        (o->mode==MFD_EXACT&&(!lease.exact||!r->s.window_sampling_qualified))) return false;
    McsColor color=mfd_vertex_color(raw,r->s.forced_tint);
    const float left=x+r->s.offset_x,top=y+r->s.offset_y;
    const float rw=(float)plane.r.w,rh=(float)plane.r.h;
    const float tw=(float)window->logical_width,th=(float)window->logical_height;
    const float u=(float)plane.r.x/tw,v=(float)plane.r.y/th,uw=rw/tw,vh=rh/th;
    if (!isfinite(left+rw)||!isfinite(top+rh)) return false;
    MfdQuad q={.font_id=r->f.native_font_id,.key=key,.layer=layer,.logical_window=*window,
        .emitted_rect=plane.r,.lease=lease,.state=r->s};
    for (unsigned i=0;i<4;++i) {
        const float dx=(float)(i&1u),dy=(float)((i>>1)&1u);
        q.corner[i]=(MfdVertex){left+dx*rw,top+dy*rh,0.f,u+dx*uw,v+dy*vh,color};
    }
    return o->submit_quad(o->ctx,&q);
}
static inline bool mfd_font_draw(const MfdOps *o,const MhdTextDraw *draw)
{
    if (!draw||!draw->font_id||!o||!o->active_state||!o->mounted_font||
        !o->pin_window||!o->submit_quad||(o->mode!=MFD_ANALYTIC_REFERENCE&&o->mode!=MFD_EXACT))
        return false;
    const char *path=strcmp(draw->font_id,"Groundhog")==0 ? "Fonts/GroundhogTexture" :
                     strcmp(draw->font_id,"NutshellNews")==0 ? "Fonts/NutshellNewsTexture" : NULL;
    if (!path) return false;
    MfdRun r={.ops=o};
    if (!o->active_state(o->ctx,&r.s)||!r.s.ordinary_damage_begin||!r.s.normal_paris_font||
        r.s.depth||!r.s.epoch||!r.s.submission||!r.s.hud_target||r.s.active_target!=r.s.hud_target||
        !r.s.projection||!r.s.simple_shader||!r.s.diffuse_data||
        r.s.viewport.w<=0||r.s.viewport.h<=0||!isfinite(r.s.offset_x)||!isfinite(r.s.offset_y)||
        (o->mode==MFD_EXACT&&!r.s.window_sampling_qualified)||
        !o->mounted_font(o->ctx,draw->font_id,&r.f)||!r.f.native_font_id||
        r.f.epoch!=r.s.epoch||!r.f.font||!r.f.plan||!r.f.actual_pages||
        !r.f.plan->n||r.f.plan->n>MFG_WMAX||!r.f.plan->bytes||
        !marvel_cooked_string_equals(r.f.font->path,path)||
        (draw->is_drop_shadow&&draw->outline.a)) return false;
    MhdColor fill=draw->fill;
    if (r.s.forced_text_color.enabled) {
        const McsColor c=r.s.forced_text_color.rgba;
        fill=(MhdColor){c.r,c.g,c.b,c.a};
    }
    return mfg_damage_run(r.f.font,draw,true,fill,mfd_glyph,&r);
}
#endif
