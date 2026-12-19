/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/* One tracked 400x240-or-smaller target. The physical depth buffer stays
 * current: each range encloses every real value for its complete tile. */
enum { TMNX_ZTW=16, TMNX_ZTH=8, TMNX_ZMAX_W=400, TMNX_ZMAX_H=240,
       TMNX_ZTILES=(TMNX_ZMAX_W/TMNX_ZTW)*(TMNX_ZMAX_H/TMNX_ZTH) };
enum { TMNX_ZTEST=1u, TMNX_ZWRITE=2u, TMNX_ZREJECT=4u };
typedef enum { TMNX_ZALWAYS, TMNX_ZGE, TMNX_ZGT, TMNX_ZUNKNOWN } TmnxZMode;
typedef struct { unsigned l,t,r,b; } TmnxZRect;
typedef struct { uint32_t lo,hi; } TmnxZRange;
typedef struct {
    const void *owner,*store;
    unsigned w,h,cols;
    TmnxZRange tile[TMNX_ZTILES];
} TmnxDepthRanges;
typedef struct { unsigned flags; bool mixed; } TmnxZPlan;

static inline unsigned tmnxZMin(unsigned a,unsigned b){return a<b?a:b;}
static inline void tmnxZInvalidate(TmnxDepthRanges *d,const void *owner){
    if(d->owner==owner){d->owner=NULL;d->store=NULL;}
}
/* Adopt only owned backing that was actually zeroed, not an initialized
 * but unknown persistent target or an offscreen target switch. */
static inline void tmnxZCleared(TmnxDepthRanges *d,const void *owner,const void *store,unsigned w,unsigned h){
    tmnxZInvalidate(d,owner);
    if(!owner||!store||!w||!h||w>TMNX_ZMAX_W||h>TMNX_ZMAX_H)return;
    d->owner=owner;d->store=store;d->w=w;d->h=h;
    d->cols=(w+TMNX_ZTW-1u)/TMNX_ZTW;
    const unsigned rows=(h+TMNX_ZTH-1u)/TMNX_ZTH;
    memset(d->tile,0,d->cols*rows*sizeof(d->tile[0]));
}
static inline bool tmnxZMatches(TmnxDepthRanges *d,const void *owner,const void *store,unsigned w,unsigned h){
    if(!owner||d->owner!=owner)return false;
    if(d->store==store&&d->w==w&&d->h==h)return true;
    /* Never resurrect older metadata if a rebind or reshape changes back. */
    tmnxZInvalidate(d,owner);
    return false;
}
static inline unsigned tmnxZFlags(TmnxZRange z,uint32_t v,TmnxZMode mode,bool write){
    if((mode==TMNX_ZGE&&v<z.lo)||(mode==TMNX_ZGT&&v<=z.lo))return TMNX_ZREJECT;
    unsigned flags=0;
    if((mode==TMNX_ZGE&&v<z.hi)||(mode==TMNX_ZGT&&v<=z.hi)||mode==TMNX_ZUNKNOWN)flags|=TMNX_ZTEST;
    if(write&&(z.lo!=v||z.hi!=v))flags|=TMNX_ZWRITE;
    return flags;
}
static inline unsigned tmnxZAt(const TmnxDepthRanges *d,unsigned x,unsigned y,
                               uint32_t v,TmnxZMode mode,bool write){
    return tmnxZFlags(d->tile[(y/TMNX_ZTH)*d->cols+x/TMNX_ZTW],v,mode,write);
}
/* A nonempty rect is already clipped to the owner. A mixture of all-pass
 * and all-fail tiles still needs the original test in an unsplit draw. */
static inline TmnxZPlan tmnxZPlan(const TmnxDepthRanges *d,TmnxZRect r,uint32_t v,TmnxZMode mode,bool write){
    const unsigned first=tmnxZAt(d,r.l,r.t,v,mode,write);
    unsigned seen=0,matched=0;
    bool mixed=false;
    for(unsigned ty=r.t/TMNX_ZTH;ty<=(r.b-1u)/TMNX_ZTH;ty++)
        for(unsigned tx=r.l/TMNX_ZTW;tx<=(r.r-1u)/TMNX_ZTW;tx++){
            const unsigned f=tmnxZFlags(d->tile[ty*d->cols+tx],v,mode,write);
            mixed|=f!=first;
            if(f!=TMNX_ZREJECT)matched++;
            seen|=f;
        }
    if(!matched)return (TmnxZPlan){TMNX_ZREJECT,false};
    if(seen&TMNX_ZREJECT)seen=(seen&~TMNX_ZREJECT)|TMNX_ZTEST;
    return (TmnxZPlan){seen,mixed};
}
/* "Full" asserts that every pixel in r was actually stored, not that a
 * draw appeared opaque. Partial/masked/uncertain writes can only widen. */
static inline void tmnxZRecord(TmnxDepthRanges *d,TmnxZRect r,uint32_t v,bool full){
    for(unsigned ty=r.t/TMNX_ZTH;ty<=(r.b-1u)/TMNX_ZTH;ty++)
        for(unsigned tx=r.l/TMNX_ZTW;tx<=(r.r-1u)/TMNX_ZTW;tx++){
            TmnxZRange *z=&d->tile[ty*d->cols+tx];
            if(full&&r.l<=tx*TMNX_ZTW&&r.t<=ty*TMNX_ZTH&&
                r.r>=tmnxZMin((tx+1u)*TMNX_ZTW,d->w)&&r.b>=tmnxZMin((ty+1u)*TMNX_ZTH,d->h))
                *z=(TmnxZRange){v,v};
            else {
                if(v<z->lo)z->lo=v;
                if(v>z->hi)z->hi=v;
            }
        }
}
