#ifndef OPENING_CPU_REFERENCE_RASTER_H
#define OPENING_CPU_REFERENCE_RASTER_H
#include "opening_scene_submit.h"
#include "opening_nxdk_shader_admission.h"
#include <stddef.h>

enum { MRR_MAX_AXIS=8192 };
typedef struct { float x,y,z; MnxsRgba vs; float u,v; } MrrInput;
typedef struct { double x,y,z; MnxsRgba vs; float u,v; } MrrVertex;
typedef struct { uint32_t w,h; size_t pitch,size; const uint8_t *rgba; } MrrImage;
typedef struct {
    uintptr_t identity;
    MrrImage image;
    uint8_t *rgba;
    uint32_t *zeta; size_t z_count,z_pitch_words;
} MrrTarget;
typedef struct { float u,v; MnxsRgba vs; } MrrVary;
typedef struct {
    uintptr_t atlas,palette;
    MnxsContract shader;
    unsigned row,rows; /* validated real backing palette height */
} MrrMaterial;
typedef struct {
    MosRect viewport,scissor;
    bool scissor_on,depth,exact;
    int cull; /* -1 rejects negative winding; 0 none; +1 rejects positive */
} MrrBatch;
typedef struct {
    void *ctx; MrrTarget dst; MrrBatch batch; bool poisoned;
    /* Resolve authoritative nonaliasing resources; same ID as dst always fails. */
    bool (*find_image)(void *,uintptr_t,MrrImage *);
    /* Actual live custom WVP and viewport. Output x/y are target top-left
     * edge units, z is final 0..1 clip/depth coordinate (not raw rank);
     * constant affine W>0/single-sample scope is required. Color is actual
     * VS output, no applying renderer tint or world offset a second time. */
    bool (*project_quad)(void *,const MrrInput[4],MrrVertex[4]);
    /* In strict mode, qualification supplies actual point texture tie and
     * target raster edge/interpolation behavior. Contract includes culling:
     * give triangle order unchanged; return covered=false for culled triangle. */
    bool (*point_xy)(void *,uintptr_t,float,float,uint32_t,uint32_t,uint32_t *,uint32_t *);
    bool (*exact_fragment_vary)(void *,const MrrVertex *,const MrrVertex *,
        const MrrVertex *,int,int,int,bool *,MrrVary *);
    /* Supplies actual non-sRGB RGBA8 ROP arithmetic/quantization; verified
     * provider must also establish the reference shader operand precision. */
    bool (*exact_rop)(void *,MnxsRgba,const uint8_t[4],uint8_t[4]);
    bool stock_shader_float_profile_verified;
    /* Explicit target quantization policy; no staged source quantization. */
    uint32_t (*encode_depth)(void *,double);
    uint8_t (*encode_unorm)(void *,float); /* caller chooses format tie policy */
} MrrSink;
typedef struct { MrrSink *s; MrrMaterial m; MrrImage atlas,palette; } MrrFetch;

static inline bool mrr_image_ok(MrrImage t)
{
    if (!t.rgba||!t.w||!t.h||t.w>MRR_MAX_AXIS||t.h>MRR_MAX_AXIS||
        t.pitch<4u*t.w||t.size<4u*t.w) return false;
    return (t.h-1u) <= (t.size-4u*t.w)/t.pitch;
}
static inline bool mrr_target_ok(const MrrSink *s)
{
    if (!s||!s->dst.identity||!mrr_image_ok(s->dst.image)||!s->dst.rgba||
        s->dst.image.rgba!=s->dst.rgba||!s->encode_unorm||!s->find_image||
        !s->project_quad||s->batch.cull < -1||s->batch.cull > 1||
        (s->batch.exact&&(!s->point_xy||!s->exact_fragment_vary||
          !s->exact_rop||!s->stock_shader_float_profile_verified))) return false;
    if (!s->batch.depth) return true;
    const MrrTarget *t=&s->dst;
    return s->encode_depth&&t->zeta&&t->z_pitch_words>=t->image.w&&
        t->z_count>=t->image.w&&
        (t->image.h-1u)<=(t->z_count-t->image.w)/t->z_pitch_words;
}
static inline uint32_t mrr_analytic_point(float v,uint32_t extent)
{
    if (v<=0) return 0;
    if (v>=1) return extent-1;
    return (uint32_t)floor((double)v*extent);
}
static inline bool mrr_fetch(void *ctx,uintptr_t key,float u,float v,MnxsRgba *out)
{
    MrrFetch *f=ctx; MrrSink *s=f->s;
    if (!isfinite(u)||!isfinite(v)||!out) return false;
    const MrrImage *t;
    if (key==f->m.atlas) t=&f->atlas;
    else if (key==f->m.palette&&f->m.shader==MNXS_INDEXED_CONTRACT) t=&f->palette;
    else return false;
    uint32_t x,y;
    if (s->batch.exact) {
        if (!s->point_xy(s->ctx,key,u,v,t->w,t->h,&x,&y)) return false;
    } else {
        x=mrr_analytic_point(u,t->w); y=mrr_analytic_point(v,t->h);
    }
    if (x>=t->w||y>=t->h) return false;
    const uint8_t *p=t->rgba+(size_t)y*t->pitch+4u*x;
    *out=(MnxsRgba){p[0]/255.f,p[1]/255.f,p[2]/255.f,p[3]/255.f};
    return true;
}
static inline bool mrr_prepare(MrrSink *s,MrrMaterial m,MrrFetch *f)
{
    if (!mrr_target_ok(s)||s->poisoned||!m.atlas||m.atlas==s->dst.identity||
        (m.shader!=MNXS_SIMPLE_CONTRACT&&m.shader!=MNXS_INDEXED_CONTRACT)) return false;
    *f=(MrrFetch){.s=s,.m=m};
    if (!s->find_image(s->ctx,m.atlas,&f->atlas)||!mrr_image_ok(f->atlas)||
        f->atlas.rgba==s->dst.rgba) return false;
    if (m.shader==MNXS_SIMPLE_CONTRACT) return !m.palette && !m.rows;
    return m.palette && m.palette!=m.atlas && m.palette!=s->dst.identity &&
        s->find_image(s->ctx,m.palette,&f->palette)&&mrr_image_ok(f->palette)&&
        f->palette.rgba!=s->dst.rgba&&m.rows==f->palette.h&&m.row<m.rows;
}
static inline double mrr_edge(const MrrVertex *a,const MrrVertex *b,double x,double y)
{ return (b->x-a->x)*(y-a->y)-(b->y-a->y)*(x-a->x); }
static inline bool mrr_top_left(const MrrVertex *a,const MrrVertex *b)
{
    const double dx=b->x-a->x,dy=b->y-a->y;
    return dy<0.0||(dy==0.0&&dx>0.0);
}
static inline bool mrr_inside(double e,const MrrVertex *a,const MrrVertex *b)
{ return e>0.0||(e==0.0&&mrr_top_left(a,b)); }
static inline float mrr_interp(float a,float b,float c,double wb,double wc)
{
    /* Keeps constant stock diffuse exactly constant on both triangles. */
    return a==b&&b==c ? a : (float)((double)a+((double)b-a)*wb+((double)c-a)*wc);
}
static inline bool mrr_analytic_vary(const MrrVertex *a,const MrrVertex *b,
     const MrrVertex *c,int x,int y,int cull,MrrVary *o)
{
    double area=mrr_edge(a,b,c->x,c->y);
    if (!area||(cull>0&&area>0)||(cull<0&&area<0)) return false;
    if (area<0) { const MrrVertex *p=b; b=c; c=p; area=-area; }
    const double px=x+.5,py=y+.5;
    const double e0=mrr_edge(b,c,px,py),e1=mrr_edge(c,a,px,py),e2=mrr_edge(a,b,px,py);
    if (!mrr_inside(e0,b,c)||!mrr_inside(e1,c,a)||!mrr_inside(e2,a,b)) return false;
    const double wb=e1/area,wc=e2/area;
    *o=(MrrVary){mrr_interp(a->u,b->u,c->u,wb,wc),mrr_interp(a->v,b->v,c->v,wb,wc),
        {mrr_interp(a->vs.r,b->vs.r,c->vs.r,wb,wc),
         mrr_interp(a->vs.g,b->vs.g,c->vs.g,wb,wc),
         mrr_interp(a->vs.b,b->vs.b,c->vs.b,wb,wc),
         mrr_interp(a->vs.a,b->vs.a,c->vs.a,wb,wc)}};
    return true;
}
static inline float mrr_clip01(float f) { return f<0.f ? 0.f : f>1.f ? 1.f : f; }
static inline bool mrr_commit(MrrFetch *f,int x,int y,uint32_t z,const MrrVary *v)
{
    MrrSink *s=f->s;
    uint32_t *zp=s->batch.depth ? s->dst.zeta+(size_t)y*s->dst.z_pitch_words+x : NULL;
    /* Safe early read only: stock sink has no stencil or shader side effects. */
    if (zp&&z>*zp) return true;
    MnxsRgba src;
    MnxsFragmentResult r=mnxs_stock_fragment(f,mrr_fetch,f->m.shader,
        f->m.atlas,f->m.palette,f->m.row,f->m.rows,v->u,v->v,v->vs,&src);
    if (r==MNXS_FRAGMENT_DISCARD) return true;
    if (r!=MNXS_FRAGMENT_SURVIVE||!isfinite(src.r)||!isfinite(src.g)||
        !isfinite(src.b)||!isfinite(src.a)) return false;
    uint8_t *dst=s->dst.rgba+(size_t)y*s->dst.image.pitch+4u*(unsigned)x;
    uint8_t next[4];
    if (s->batch.exact) {
        if (!s->exact_rop(s->ctx,src,dst,next)) return false;
    } else {
        const float out[4]={src.r,src.g,src.b,src.a};
        const float inv=1.0f-mrr_clip01(src.a);
        for (unsigned i=0;i<4;++i)
            next[i]=s->encode_unorm(s->ctx,mrr_clip01(mrr_clip01(out[i])+(dst[i]/255.f)*inv));
    }
    for (unsigned i=0;i<4;++i) dst[i]=next[i];
    if (zp) *zp=z;
    return true;
}
static inline void mrr_clip_rect(MosRect r,int64_t *x0,int64_t *y0,int64_t *x1,int64_t *y1)
{
    const int64_t right=(int64_t)r.x+(r.w>0?r.w:0),bottom=(int64_t)r.y+(r.h>0?r.h:0);
    if (*x0<r.x) *x0=r.x;
    if (*y0<r.y) *y0=r.y;
    if (*x1>right) *x1=right;
    if (*y1>bottom) *y1=bottom;
}
static inline bool mrr_quad(MrrSink *s,MrrMaterial m,const MrrInput q[4])
{
    MrrFetch f; MrrVertex v[4];
    if (!s||s->poisoned) return false;
    if (!q||!mrr_prepare(s,m,&f)||!s->project_quad(s->ctx,q,v)) goto reject;
    for (unsigned i=0;i<4;++i) {
        if (!isfinite(v[i].x)||!isfinite(v[i].y)||!isfinite(v[i].z)||
            !isfinite(v[i].u)||!isfinite(v[i].v)||!isfinite(v[i].vs.r)||
            !isfinite(v[i].vs.g)||!isfinite(v[i].vs.b)||!isfinite(v[i].vs.a)||
            fabs(v[i].x)>1e9||fabs(v[i].y)>1e9||v[i].z!=v[0].z||
            v[i].vs.r<0||v[i].vs.r>1||v[i].vs.g<0||v[i].vs.g>1||
            v[i].vs.b<0||v[i].vs.b>1||v[i].vs.a<0||v[i].vs.a>1) goto reject;
    }
    if (v[0].z<0||v[0].z>1) return true; /* only admitted constant clipZ */
    uint32_t z=s->batch.depth ? s->encode_depth(s->ctx,v[0].z) : 0;
    int64_t x0=0,y0=0,x1=s->dst.image.w,y1=s->dst.image.h;
    mrr_clip_rect(s->batch.viewport,&x0,&y0,&x1,&y1);
    if (s->batch.scissor_on) mrr_clip_rect(s->batch.scissor,&x0,&y0,&x1,&y1);
    /* No bbox assumption in exact mode: selected backend's own
     * snap/coverage can touch a pixel outside the ideal bbox. */
    if (!s->batch.exact) {
        double lx=v[0].x,rx=lx,ly=v[0].y,ry=ly;
        for (unsigned i=1;i<4;++i) {
            lx=fmin(lx,v[i].x); rx=fmax(rx,v[i].x);
            ly=fmin(ly,v[i].y); ry=fmax(ry,v[i].y);
        }
        const int64_t l=(int64_t)ceil(lx-.5),r=(int64_t)floor(rx-.5)+1,
                      t=(int64_t)ceil(ly-.5),b=(int64_t)floor(ry-.5)+1;
        if (x0<l) x0=l; if (x1>r) x1=r;
        if (y0<t) y0=t; if (y1>b) y1=b;
    }
    if (x0>=x1||y0>=y1) return true;
    static const unsigned tri[2][3]={{0,1,2},{3,2,1}};
    /* Deferred global order is set by scene caller. Physical triangle order
     * here is preserved even if a provider supplied nonconvex coordinates. */
    for (unsigned i=0;i<2;++i) {
        const MrrVertex *a=v+tri[i][0],*b=v+tri[i][1],*c=v+tri[i][2];
        for (int y=(int)y0;y<y1;++y) for (int x=(int)x0;x<x1;++x) {
            bool covered;
            MrrVary vary;
            if (s->batch.exact) {
                if (!s->exact_fragment_vary(s->ctx,a,b,c,x,y,s->batch.cull,&covered,&vary))
                    goto reject;
            } else covered=mrr_analytic_vary(a,b,c,x,y,s->batch.cull,&vary);
            if (covered&&!mrr_commit(&f,x,y,z,&vary)) goto reject;
        }
    }
    return true;
reject:
    s->poisoned=true;
    return false;
}
#endif
