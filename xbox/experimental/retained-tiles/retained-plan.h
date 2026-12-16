/* SPDX-License-Identifier: GPL-3.0-or-later
 * Shared source-only plan; tile dimensions are logical pixels, not a grid.
 * IDs must come from exact immutable descriptor + backing-generation
 * interning, not unchecked hashes, changing pointers or camera heuristics. */
#ifndef TMNX_RETAINED_PLAN_H
#define TMNX_RETAINED_PLAN_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

enum { TT_W=25,TT_H=15,TT_COLS=16,TT_ROWS=16,TT_COUNT=256,TT_MAX=224 };
enum TtWork { TT_BUST, TT_REUSE, TT_FROM_PREFIX, TT_FROM_SEED };
typedef struct { uint16_t x0,y0,x1,y1;uint64_t id; } TtContributor;
typedef struct { uint64_t ordered[TT_MAX];uint16_t n; } TtList;
typedef struct { enum TtWork work;uint16_t at,matched; } TtPlan;
typedef struct { TtList list[TT_COUNT];uint64_t seed; } TtFrame;

static inline bool ttCollect(TtFrame *p,const TtContributor *op,unsigned n,uint64_t seed){
    if(!p||(!op&&n)||n>TT_MAX||!seed)return false;
    p->seed=0;
    for(unsigned t=0;t<TT_COUNT;t++)p->list[t].n=0;
    for(unsigned i=0;i<n;i++){
        const TtContributor *r=op+i;
        if(!r->id||r->x0>r->x1||r->y0>r->y1||r->x1>400||r->y1>240)return false;
        if(r->x0==r->x1||r->y0==r->y1)continue;
        for(unsigned y=r->y0/TT_H;y<=(r->y1-1u)/TT_H;y++)
            for(unsigned x=r->x0/TT_W;x<=(r->x1-1u)/TT_W;x++){
                TtList *d=&p->list[y*TT_COLS+x];
                d->ordered[d->n++]=r->id;
            }
    }
    p->seed=seed;
    return true;
}
/* prefix is a previously stored BOTH-color-and-D24 checkpoint in the old
 * list, not a screen capture or the old final planes. Retained prefix cannot
 * be used when a moved/removed/lowered command changed before that frontier. */
static inline TtPlan ttPlan(const TtFrame *old,const TtFrame *cur,unsigned t,
                            bool fullValid,bool prefixValid,unsigned prefix){
    if(!old||!cur||!cur->seed||t>=TT_COUNT)return (TtPlan){TT_BUST,0,0};
    if(!old->seed||old->seed!=cur->seed)return (TtPlan){TT_FROM_SEED,0,0};
    const TtList *a=old->list+t,*b=cur->list+t;
    unsigned i=0;while(i<a->n&&i<b->n&&a->ordered[i]==b->ordered[i])i++;
    if(i==a->n&&i==b->n&&fullValid)return (TtPlan){TT_REUSE,0,(uint16_t)i};
    if(prefixValid&&prefix&&prefix<=i)return (TtPlan){TT_FROM_PREFIX,(uint16_t)prefix,(uint16_t)i};
    return (TtPlan){TT_FROM_SEED,0,(uint16_t)i};
}
/* Full explicit sampling/output key. No trusting only CRTC pitch/resolution;
 * origin, overscan, color format, per-physical-page allocation lifetime and
 * sample table generation decide whether remembered RGB is still present. */
typedef struct {
    uint64_t bufferLife,sampleLife;
    uint32_t pitch,w,h,x,y,cw,ch,format;
} TtLayout;
typedef struct {
    TtLayout layout;uint64_t outputGeneration[TT_COUNT];bool valid;
} TtPage;
static inline bool ttSameLayout(const TtLayout *a,const TtLayout *b){
    return a->bufferLife&&a->sampleLife&&a->bufferLife==b->bufferLife&&a->sampleLife==b->sampleLife&&
        a->pitch==b->pitch&&a->w==b->w&&a->h==b->h&&a->x==b->x&&a->y==b->y&&
        a->cw==b->cw&&a->ch==b->ch&&a->format==b->format;
}
static inline bool ttDirtyPage(const TtPage *p,const TtLayout *v,unsigned k,uint64_t g){
    return !p||!v||k>=TT_COUNT||!g||!p->valid||
          !ttSameLayout(&p->layout,v)||p->outputGeneration[k]!=g;
}
/* Call after every required pixel write, black bars included on layout
 * changes. Failure poisons the remembered picture, not the backing itself. */
static inline bool ttSealPage(TtPage *p,const TtLayout *v,const uint64_t *gens,bool success){
    if(!p)return false;
    p->valid=false;
    if(!v||!gens||!success||!v->bufferLife||!v->sampleLife)return false;
    for(unsigned i=0;i<TT_COUNT;i++)if(!gens[i])return false;
    p->layout=*v;
    for(unsigned i=0;i<TT_COUNT;i++)p->outputGeneration[i]=gens[i];
    p->valid=true;return true;
}
#endif
