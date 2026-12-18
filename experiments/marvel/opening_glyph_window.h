#ifndef OPENING_GLYPH_WINDOW_H
#define OPENING_GLYPH_WINDOW_H
#include "cooked_scene_read.h"
#include "opening_texture_xnb_meta.h"
#include "opening_hud_receipts.h"
#include <math.h>
#include <string.h>

enum { MFG_LIMIT=64,MFG_WMAX=3*MFG_LIMIT,MFG_PAGES=2 };
enum MfgLayer { MFG_MAIN,MFG_EDGE,MFG_GRAD };
typedef struct { int32_t x,y,w,h; } MfgRect;
typedef struct { int32_t page; MfgRect r; } MfgPlane;
typedef struct { uint16_t key; int32_t kerning,offset_y; MfgPlane plane[3]; } MfgGlyph;
typedef struct {
    int32_t spacing,size,space;
    MarvelCookedBytes path; /* borrowed exact owner-settings TextureFilename */
    uint32_t all_count; unsigned n;
    MfgGlyph glyph[MFG_LIMIT];
} MfgFont;
typedef struct { uintptr_t id; uint64_t epoch; MxtMeta xnb; } MfgPage;
typedef struct {
    uintptr_t id; uint64_t epoch;
    unsigned logical_width,logical_height;
    MfgRect authored,window;
    uint32_t source_start,source_stride,pitch;
    uint64_t offset,bytes;
    uint16_t key; enum MfgLayer layer;
} MfgWindow;
typedef struct { unsigned n; uint64_t bytes; MfgWindow window[MFG_WMAX]; } MfgPlan;
static inline bool mfg_rect(MarvelCookedReader *r,MfgRect *q)
{
    return marvel_cooked_i32(r,&q->x)&&marvel_cooked_i32(r,&q->y)&&
           marvel_cooked_i32(r,&q->w)&&marvel_cooked_i32(r,&q->h);
}
static inline bool mfg_read(MarvelCookedBytes b,const char *expected_path,
   const uint16_t *keys,unsigned n,MfgFont *out)
{
    if (!b.data||!expected_path||!keys||!out||!n||n>MFG_LIMIT) return false;
    for (unsigned i=0;i<n;++i) for (unsigned j=0;j<i;++j)
        if (keys[i]==keys[j]) return false;
    MarvelCookedReader r={b,0}; MarvelCookedBytes tag; MfgFont f={0};
    uint8_t seen[8192]={0}; int32_t count,maxpage=0;
    if (!marvel_cooked_string(&r,&tag)||
        !marvel_cooked_string_equals(tag,"ParisSerializer.GameFontReadWriter")||
        !marvel_cooked_i32(&r,&f.spacing)||!marvel_cooked_i32(&r,&f.size)||
        !marvel_cooked_i32(&r,&count)||count<=0||count>65536||
        (size_t)count>(b.size-r.at)/72u) return false;
    for (int32_t i=0;i<count;++i) {
        MfgGlyph g={0}; int32_t k;
        MfgPlane *m=g.plane+MFG_MAIN,*o=g.plane+MFG_EDGE,*a=g.plane+MFG_GRAD;
        if (!marvel_cooked_i32(&r,&k)||k<0||k>65535||
            !marvel_cooked_i32(&r,&a->page)||!mfg_rect(&r,&a->r)||
            !marvel_cooked_i32(&r,&g.kerning)||!marvel_cooked_i32(&r,&m->page)||
            !marvel_cooked_i32(&r,&g.offset_y)||!marvel_cooked_i32(&r,&o->page)||
            !mfg_rect(&r,&o->r)||!mfg_rect(&r,&m->r)) return false;
        unsigned index=(unsigned)k/8u,bit=1u<<((unsigned)k%8u);
        if (seen[index]&bit) return false;
        seen[index]|=(uint8_t)bit; g.key=(uint16_t)k;
        for (unsigned j=0;j<3;++j) {
            if (g.plane[j].page>=MFG_PAGES) return false;
            if (g.plane[j].page>maxpage) maxpage=g.plane[j].page;
        }
        for (unsigned j=0;j<n;++j) if (keys[j]==g.key) {
            f.glyph[f.n++]=g;break;
        }
    }
    if (!marvel_cooked_i32(&r,&f.space)||!marvel_cooked_string(&r,&f.path)||
        r.at!=b.size||maxpage!=MFG_PAGES-1||
        !marvel_cooked_string_equals(f.path,expected_path)) return false;
    f.all_count=(uint32_t)count;*out=f;return true;
}
static inline const MfgGlyph *mfg_key(const MfgFont *f,uint16_t k)
{
    if (!f||f->n>MFG_LIMIT) return NULL;
    for (unsigned i=0;i<f->n;++i) if (f->glyph[i].key==k) return f->glyph+i;
    return NULL;
}
static inline bool mfg_numeric_ready(const MfgFont *f)
{
    if (!mfg_key(f,'?')||!mfg_key(f,'-')) return false;
    for (uint16_t k='0';k<='9';++k) if (!mfg_key(f,k)) return false;
    return true;
}
static inline bool mfg_page(const MfgPage *p)
{
    const MxtMeta *t=&p->xnb;
    return p->id&&p->epoch&&t->format==MXT_COLOR_RGBA8&&
        t->mip_count==1&&t->observed_mip_records==1&&
        t->width&&t->height&&t->width<=MXT_XNB_MAX_AXIS&&t->height<=MXT_XNB_MAX_AXIS&&
        t->mip[0].width==t->width&&t->mip[0].height==t->height&&
        t->mip[0].block_bytes==4u*t->width*t->height&&
        (uint64_t)t->mip[0].offset+t->mip[0].block_bytes==t->xnb_bytes;
}
/* Page IDs must already resolve exact path+decimal page. Capture all selected
 * windows once and never consume actual pixel bytes from this planner. */
static inline bool mfg_plan(const MfgFont *f,const MfgPage page[MFG_PAGES],
   unsigned layers,unsigned halo,unsigned align,uint64_t budget,MfgPlan *out)
{
    if (!f||!page||!out||!budget||!layers||(layers&~7u)||halo>1||
        !align||align>256||(align&(align-1u))||f->n>MFG_LIMIT||
        !mfg_page(page)||!mfg_page(page+1)||page[0].id==page[1].id) return false;
    MfgPlan t={0};
    for (unsigned i=0;i<f->n;++i) for (unsigned j=0;j<3;++j) {
        if (!(layers&(1u<<j))) continue;
        const MfgGlyph *g=f->glyph+i; const MfgPlane *s=g->plane+j;
        if (j!=MFG_MAIN&&s->page<0) continue;
        if (s->page<0||s->page>=MFG_PAGES) return false;
        const MfgPage *p=page+s->page; const MfgRect r=s->r;
        const uint32_t w=p->xnb.width,h=p->xnb.height;
        if (r.x<0||r.y<0||r.w<=0||r.h<=0||
            (int64_t)r.x+r.w>w||(int64_t)r.y+r.h>h) return false;
        int l=r.x-(int)halo,y=r.y-(int)halo,rr=r.x+r.w+(int)halo,bb=r.y+r.h+(int)halo;
        if (l<0) l=0;
        if (y<0) y=0;
        if (rr>(int)w) rr=(int)w;
        if (bb>(int)h) bb=(int)h;
        const uint32_t stride=4u*w,pitch=(4u*(unsigned)(rr-l)+align-1u)&~(align-1u);
        const uint64_t need=(uint64_t)pitch*(unsigned)(bb-y);
        if (need>budget-t.bytes||t.n>=MFG_WMAX) return false;
        t.window[t.n++]=(MfgWindow){p->id,p->epoch,w,h,r,{l,y,rr-l,bb-y},
            p->xnb.mip[0].offset+(uint32_t)y*stride+4u*(unsigned)l,
            stride,pitch,t.bytes,need,g->key,(enum MfgLayer)j};
        t.bytes+=need;
    }
    *out=t;return true;
}
typedef bool (*MfgRequest)(void *,const MfgWindow *);
static inline bool mfg_request(const MfgPlan *p,MfgRequest r,void *ctx)
{
    if (!p||!r||p->n>MFG_WMAX) return false;
    for (unsigned i=0;i<p->n;++i) if (!r(ctx,p->window+i)) return false;
    return true;
}
static inline unsigned mfg_decimal(int32_t v,uint16_t out[11])
{
    uint16_t rev[10]; unsigned n=0,at=0; uint32_t u=(uint32_t)v;
    if (v<0) { out[at++]='-';u=0u-u; }
    do { rev[n++]=(uint16_t)('0'+u%10u);u/=10u; } while (u);
    while (n) out[at++]=rev[--n];
    return at;
}
static inline float mfg_even(float v)
{
    double d=v,f=floor(d),r=d-f;
    return (float)((r>.5||(r==.5&&fmod(f,2.0)!=0.0))?f+1.0:f);
}
typedef bool (*MfgSubmit)(void *,uint16_t,enum MfgLayer,MfgPlane,float,float,MhdColor);
/* Stock ordinary damage route only at scale 1. put must check actual source
 * planes/window/generation and renderer role before accepting any command. */
static inline bool mfg_damage_run(const MfgFont *f,const MhdTextDraw *draw,
    bool actual_ordinary_shader,MhdColor effective_fill,MfgSubmit put,void *ctx)
{
    if (!draw||!put||!actual_ordinary_shader||!mfg_numeric_ready(f)||
        !isfinite(draw->center_x)||!isfinite(draw->y)||
        fabsf(draw->center_x)>1e8f||fabsf(draw->y)>1e8f) return false;
    uint16_t text[11]; unsigned n=mfg_decimal(draw->text_integer,text);
    const MfgGlyph *g[11]; float width=0;
    for (unsigned i=0;i<n;++i) {
        g[i]=mfg_key(f,text[i]); const MfgPlane m=g[i]->plane[MFG_MAIN];
        const int64_t spacing=(int64_t)f->spacing+g[i]->kerning;
        if (m.page<0||m.page>=MFG_PAGES||m.r.w<=0||m.r.w>MXT_XNB_MAX_AXIS||
            spacing< -MXT_XNB_MAX_AXIS||spacing>MXT_XNB_MAX_AXIS||
            g[i]->offset_y< -MXT_XNB_MAX_AXIS||g[i]->offset_y>MXT_XNB_MAX_AXIS) return false;
        width+=(float)m.r.w;
        if (i+1<n) width+=(float)spacing;
    }
    float x=mfg_even(draw->center_x-ceilf(.5f*width)),y=mfg_even(draw->y);
    for (unsigned i=0;i<n;++i) {
        const float dy=y+(float)g[i]->offset_y;
        const MfgPlane m=g[i]->plane[MFG_MAIN]; MfgPlane o=g[i]->plane[MFG_EDGE];
        if (draw->outline.a&&o.page>=0&&!draw->is_drop_shadow) {
            if (o.page>=MFG_PAGES||o.r.x<0||o.r.x>=MXT_XNB_MAX_AXIS||
                o.r.w<=0||o.r.w>MXT_XNB_MAX_AXIS) return false;
            float dx=x;
            if (draw->outline.a<255&&i) { ++o.r.x;--o.r.w;dx+=1.f; }
            if (o.r.w>0&&!put(ctx,text[i],MFG_EDGE,o,dx,dy,draw->outline)) return false;
        }
        if (effective_fill.a&&!put(ctx,text[i],MFG_MAIN,m,x,dy,effective_fill)) return false;
        x+=(float)m.r.w;
        if (i+1<n) x+=(float)((int64_t)f->spacing+g[i]->kerning);
    }
    return true;
}
#endif
