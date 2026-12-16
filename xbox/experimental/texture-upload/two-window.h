/* SPDX-License-Identifier: GPL-3.0-or-later
 * Detached experimental geometry, no allocator, DLL, timers or DMA side effects.
 * Include original validated window.h before this header. */
#ifndef TMNX_TWO_WINDOW_H
#define TMNX_TWO_WINDOW_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <math.h>

enum { TW_DRAWS=384, TW_PROBES=4, TW_PAGE=4096, TW_MIN_SAVE=32768 };
enum { TW_SORT_BUDGET=81920u, TW_SAMPLE_BUDGET=65536u };
enum TwStatus { TW_REJECT, TW_ORIGINAL, TW_SPLIT };
typedef struct { uint16_t l,r,t,b; } TwBounds;
typedef struct { float ua,ub,va,vb; } TwUV;
typedef struct {
    TwBounds area; TwUV in;
    uint16_t nx,ny;
    bool swap,nearest,palette,admitted; /* old semantic approval is mandatory */
} TwDraw;
typedef struct {
    TxWindow q[2];
    unsigned bytesOld,bytesBoth,n;
    uint8_t plane[TW_DRAWS];
    TwUV coordinates[TW_DRAWS];
} TwPlan;
typedef struct {
    TxWindow q[2];
    unsigned pages, axis;
    uint16_t boundary;
} TwChoice;
typedef struct { unsigned n; TwChoice candidate[TW_PROBES];
    TwBounds suffix[TW_DRAWS]; uint16_t order[TW_DRAWS],center[TW_DRAWS]; TwPlan tentative;
} TwScratch;
typedef struct { unsigned sort,sample; } TwQuota;
static inline TwQuota twFrameQuota(void) {return (TwQuota){TW_SORT_BUDGET,TW_SAMPLE_BUDGET};}

static inline bool twSame(TxWindow a,TxWindow b) {
    return a.x==b.x&&a.y==b.y&&a.w==b.w&&a.h==b.h;
}
static inline unsigned twBytes(TxWindow q) {
    return (q.w*q.h+TW_PAGE-1u)&~(TW_PAGE-1u);
}
static inline bool twValid(TxWindow q,unsigned w,unsigned h) {
    return tmxWindowDim(w)&&tmxWindowDim(h)&&tmxWindowDim(q.w)&&tmxWindowDim(q.h)&&
           q.w<=w&&q.h<=h&&q.x<=w-q.w&&q.y<=h-q.h&&!((q.x|q.y)&7u);
}
static inline TwBounds twUnion(TwBounds a,TwBounds b) {
    return (TwBounds){a.l<b.l?a.l:b.l,a.r>b.r?a.r:b.r,a.t<b.t?a.t:b.t,a.b>b.b?a.b:b.b};
}
static inline unsigned twCentre(TwBounds a,unsigned axis) {
    return axis?a.t+a.b:a.l+a.r;
}
static inline bool twFit(TwBounds a,unsigned w,unsigned h,TxWindow *out) {
    return tmxWindowFit(a.l,a.r,a.t,a.b,w,h,out);
}
static inline bool twContained(TwBounds a,TxWindow q) {
    return q.x<=a.l&&a.l<=a.r&&a.r<q.x+q.w&&q.y<=a.t&&a.t<=a.b&&a.b<q.y+q.h;
}
static inline bool twRebase(const TwDraw *d,unsigned w,unsigned h,TxWindow q,TwUV *out) {
    if(!d||!out||!twContained(d->area,q)||!twValid(q,w,h))return false;
    const bool s=d->swap;
    if(!d->nx||d->nx>400||!d->ny||d->ny>240)return false;
    return tmxWindowAxis(d->nx,s?h:w,s?q.y:q.x,s?q.h:q.w,d->in.ua,d->in.ub,&out->ua,&out->ub)&&
           tmxWindowAxis(d->ny,s?w:h,s?q.x:q.y,s?q.w:q.h,d->in.va,d->in.vb,&out->va,&out->vb);
}
static inline void twRemember(TwScratch *s,TwChoice c) {
    unsigned at=0;
    while(at<s->n&&s->candidate[at].pages<=c.pages) {
        TwChoice p=s->candidate[at];
        if(p.pages==c.pages&&twSame(p.q[0],c.q[0])&&twSame(p.q[1],c.q[1])&&
           p.axis==c.axis&&p.boundary==c.boundary)return;
        ++at;
    }
    if(at==TW_PROBES)return;
    unsigned len=s->n<TW_PROBES?++s->n:TW_PROBES;
    for(unsigned i=len-1u;i>at;--i)s->candidate[i]=s->candidate[i-1u];
    s->candidate[at]=c;
}
/* Entire original draw order remains external. Bounded geometric sort/cuts,
 * at most four true sampler trials. Per-source index ordinals only; never
 * coalesce draws, shade palettes, change scoped alpha policy, or touch mirrors.
 * Unsupported filter, not-yet-admitted owner or different format preserves
 * the original route. Caller uses output only on TW_SPLIT. */
static inline enum TwStatus twChooseWithBudget(const TwDraw *d,unsigned n,unsigned w,unsigned h,
                                     bool indexedL8,TxWindow prior,TwScratch *s,TwPlan *out,TwQuota*quota) {
    if(!d||!s||!out||!quota||out==&s->tentative||!n||n>TW_DRAWS||!twValid(prior,w,h))return TW_REJECT;
    if(!indexedL8||n<2)return TW_ORIGINAL;
    const unsigned bytes=twBytes(prior);
    if(bytes<=TW_MIN_SAVE+2u*TW_PAGE)return TW_ORIGINAL;
    for(unsigned i=0;i<n;++i) {
        if(!d[i].nearest||!d[i].palette||!d[i].admitted)return TW_ORIGINAL;
        if(!twContained(d[i].area,prior)||!d[i].nx||d[i].nx>400||!d[i].ny||d[i].ny>240||
           !isfinite(d[i].in.ua)||!isfinite(d[i].in.ub)||!isfinite(d[i].in.va)||!isfinite(d[i].in.vb))
            return TW_REJECT;
    }
    s->n=0;
    for(unsigned axis=0;axis<2;++axis) {
        /* Counts capped by packets; insertion sort avoids callback and heap.
         * already-collected repeated coordinates naturally stay grouped. */
        for(unsigned i=0;i<n;++i) {
            if(!quota->sort)return TW_ORIGINAL;
            --quota->sort;
            const uint16_t k=(uint16_t)twCentre(d[i].area,axis);
            unsigned j=i;
            while(j&&s->center[j-1u]>k) {
                if(!quota->sort)return TW_ORIGINAL;
                --quota->sort;
                s->center[j]=s->center[j-1u];
                s->order[j]=s->order[j-1u];
                --j;
            }
            s->center[j]=k;s->order[j]=(uint16_t)i;
        }
        s->suffix[n-1u]=d[s->order[n-1u]].area;
        for(unsigned i=n-1u;i;--i)s->suffix[i-1u]=twUnion(d[s->order[i-1u]].area,s->suffix[i]);
        TwBounds pre=d[s->order[0]].area;
        for(unsigned i=1;i<n;++i) {
            /* Cut only between distinct centers. Each submitted quad remains
             * entirely within one rectangular view: no seam or new draw. */
            if(s->center[i-1u]<s->center[i]) {
                TxWindow a,b;
                if(twFit(pre,w,h,&a)&&twFit(s->suffix[i],w,h,&b)&&!twSame(a,b)) {
                    const unsigned cost=twBytes(a)+twBytes(b);
                    if(cost+TW_MIN_SAVE<=bytes)
                        twRemember(s,(TwChoice){.q={a,b},.pages=cost,.axis=axis,.boundary=s->center[i-1u]});
                }
            }
            pre=twUnion(pre,d[s->order[i]].area);
        }
    }
    for(unsigned k=0;k<s->n;++k) {
        TwChoice c=s->candidate[k];TwPlan *p=&s->tentative;
        unsigned i=0,occ[2]={0,0};
        for(;i<n;++i) {
            const unsigned b=twCentre(d[i].area,c.axis)>c.boundary;
            const unsigned samples=d[i].nx+d[i].ny;
            if(quota->sample<samples)return TW_ORIGINAL;
            quota->sample-=samples;
            if(!twRebase(d+i,w,h,c.q[b],&p->coordinates[i]))break;
            p->plane[i]=(uint8_t)b;++occ[b];
        }
        if(i==n&&occ[0]&&occ[1]) {
            p->q[0]=c.q[0];p->q[1]=c.q[1];p->bytesOld=bytes;p->bytesBoth=c.pages;p->n=n;
            /* Explicit inhabited fields only. No unrelated scratch/pointers
             * escape when the optional path has to keep the original plan. */
            out->q[0]=p->q[0];out->q[1]=p->q[1];out->bytesOld=bytes;out->bytesBoth=c.pages;out->n=p->n;
            for(i=0;i<n;++i){out->plane[i]=p->plane[i];out->coordinates[i]=p->coordinates[i];}
            return TW_SPLIT;
        }
    }
    return TW_ORIGINAL;
}
static inline enum TwStatus twChoose(const TwDraw *d,unsigned n,unsigned w,unsigned h,
                                     bool indexedL8,TxWindow prior,TwScratch *s,TwPlan *out) {
    TwQuota q=twFrameQuota();
    return twChooseWithBudget(d,n,w,h,indexedL8,prior,s,out,&q);
}
#endif
