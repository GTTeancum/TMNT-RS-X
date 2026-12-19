/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Include after pixel math, dictionary, depth ranges, and MMX ABI. Each
 * slice is an index into the one original draw's maps, so its 16.16
 * sampling phase cannot restart at the tile boundary. */
typedef struct {
    TmnxZRect clip;
    TmnxDepthRanges *ranges;
    const uint8_t *tex;
    const TmTd *dict;
    const uint32_t *pal;
    const unsigned *xOff,*rowMap;
    TmnxIndexBands *bands;
    uint32_t *color,*z;
    unsigned stride,alphaReq;
    uint32_t depth,zMax;
    bool writeC,lanes;
} DepthMappedIndex;

static void paintDepthIndexSlice(const DepthMappedIndex *m,TmnxZRect r,unsigned flags){
    const bool useZ=(flags&TMNX_ZTEST)!=0,writeZ=(flags&TMNX_ZWRITE)!=0;
    if((flags&TMNX_ZREJECT)||(!writeZ&&!m->writeC))return;
    const unsigned xBase=r.l-m->clip.l,yBase=r.t-m->clip.t;
    const unsigned n=r.r-r.l,h=r.b-r.t;
    const unsigned *xOff=m->xOff+xBase,*rowMap=m->rowMap+yBase;
    uint32_t *cp=m->color+r.t*m->stride+r.l,*dp=m->z+r.t*m->stride+r.l;
#if defined(TMNX_RASTER_LANES) && defined(TMNX_XBOX_MMX_KERNELS)
    if(m->lanes&&writeZ){
        tmnxMmxIndexed(m->tex,m->dict,m->pal,cp,dp,m->stride,n,h,xOff,rowMap,m->bands,xBase,
                       m->depth,m->zMax,m->alphaReq,useZ,m->writeC);
    }else if(m->lanes&&!useZ){
        tmnxMmxIndexedColor(m->tex,m->dict,m->pal,cp,m->stride,n,h,xOff,rowMap,m->bands,xBase);
    }else
#endif
    {
        for(unsigned y=0;y<h;y++){
            const unsigned row=rowMap[y],low=m->bands?indexedBandsRow(m->bands,m->dict,row):0u;
            uint32_t *out=cp+y*m->stride,*z=dp+y*m->stride;
            for(unsigned x=0;x<n;x++){
                if(useZ&&z[x]>m->zMax)continue;
                const unsigned id=m->bands?indexedBandsSample(m->bands,low,xBase+x):
                    m->dict?td_byte(m->dict,row+xOff[x]):m->tex[row+xOff[x]];
                const uint32_t src=m->pal[id];
                const unsigned a=src>>24;
                if(a<m->alphaReq)continue;
                if(writeZ)z[x]=m->depth;
                if(m->writeC&&a)out[x]=a==255?src:blendNormal(src,out[x]);
            }
        }
    }
    /* Only alphaReq zero guarantees full nearest coverage. In that case
       transparent pixels really do write depth. Never certify a mask. */
    if(writeZ)tmnxZRecord(m->ranges,r,m->depth,!useZ&&!m->alphaReq);
}

#if defined(TMNX_COOKED_BAND_SWEEP) && defined(TMNX_RASTER_LANES) && defined(TMNX_XBOX_MMX_KERNELS)
#include "indexed-sweep.h"

/* The old split reads each 16x8 tile's pre-draw values, then touches only
 * that run's tile records. Snapshot those same conservative classes first;
 * no two runs own any common tile. Neither plan can affect another draw. */
static __attribute__((noinline)) bool paintIndexedBandSweep(const DepthMappedIndex *m,TmnxZPlan plan,TmnxZMode compare){
    const TmnxZRect c=m->clip;
    if(!m->ranges||m->ranges->store!=m->z||m->ranges->w!=m->stride||
       m->ranges->w>TMNX_ZMAX_W||m->ranges->h>TMNX_ZMAX_H||
       c.l>=c.r||c.t>=c.b||c.r>m->ranges->w||c.b>m->ranges->h||
       c.r-c.l<8u||c.b-c.t<4u||compare==TMNX_ZUNKNOWN||
       !m->lanes||!m->bands||!m->dict||!m->color||!m->z||
       m->color==m->z||!m->writeC||m->alphaReq>255u)
        return false;
    /* Keep the old uniform no-test or color-only path entirely. For uniform
     * tested quads the main return is early lane rejection / store elision.
     * A mixed draw can also profit from un-replaying its source row keys. */
    if(!plan.mixed&&(!(plan.flags&TMNX_ZTEST)||(plan.flags&TMNX_ZREJECT)))return false;

    TmnxZIndexSweep b;
    unsigned nb=0,nr=0,active=0,tested=0;
    if(!plan.mixed){
        unsigned width=c.r-c.l,height=c.b-c.t;
        if(width*height<1024u)return false;
        b.band[nb++]=(TmnxZSweepBand){0,1,(uint16_t)height};
        b.run[nr++]=(TmnxZSweepRun){(uint16_t)width,(uint8_t)plan.flags,0};
    }else{
        for(unsigned y=c.t;y<c.b;){
            unsigned bottom=tmnxZMin((y/TMNX_ZTH+1u)*TMNX_ZTH,c.b);
            const unsigned first=nr;
            unsigned x=c.l,flags=tmnxZAt(m->ranges,x,y,m->depth,compare,true);
            while(x<c.r){
                unsigned right=tmnxZMin((x/TMNX_ZTW+1u)*TMNX_ZTW,c.r);
                unsigned next=flags;
                while(right<c.r){
                    next=tmnxZAt(m->ranges,right,y,m->depth,compare,true);
                    if(next!=flags)break;
                    right=tmnxZMin(right+TMNX_ZTW,c.r);
                }
                if(nr==TMNX_SWEEP_RUNS)return false;
                b.run[nr++]=(TmnxZSweepRun){(uint16_t)(right-c.l),(uint8_t)flags,0};
                if(!(flags&TMNX_ZREJECT)){
                    active++;
                    if(flags&TMNX_ZTEST)tested+=(right-x)*(bottom-y);
                }
                x=right;
                flags=next; /* Carry the mismatched tile instead of classifying it twice. */
            }
            if(nb==TMNX_SWEEP_BANDS)return false;
            b.band[nb++]=(TmnxZSweepBand){(uint16_t)first,(uint16_t)(nr-first),(uint16_t)(bottom-c.t)};
            y=bottom;
        }
        /* Don't spend a new lane dispatch on trivial subdivisions. This is
         * a structural gate, not a claimed cycle crossover or frame gain. */
        if(!active||(active<3u&&tested<1024u))return false;
    }
    b.count=(uint16_t)nb;
    tmnxMmxIndexedBandSweep(m->dict,m->pal,m->color+c.t*m->stride+c.l,
                            m->z+c.t*m->stride+c.l,m->stride,m->rowMap,m->bands,
                            &b,m->depth,m->zMax,m->alphaReq!=0);
    unsigned top=0;
    for(unsigned j=0;j<nb;j++){
        const TmnxZSweepBand q=b.band[j];
        unsigned left=0;
        for(unsigned i=q.first;i<(unsigned)q.first+q.count;i++){
            const TmnxZSweepRun r=b.run[i];
            if((r.flags&(TMNX_ZREJECT|TMNX_ZWRITE))==TMNX_ZWRITE)
                tmnxZRecord(m->ranges,(TmnxZRect){c.l+left,c.t+top,c.l+r.end,c.t+q.end},
                             m->depth,!(r.flags&TMNX_ZTEST)&&m->alphaReq==0);
            left=r.end;
        }
        top=q.end;
    }
    return true;
}
#endif

static void paintDepthIndex(const DepthMappedIndex *m,TmnxZPlan plan,TmnxZMode compare){
    const TmnxZRect clip=m->clip;
    if(!plan.mixed){paintDepthIndexSlice(m,clip,plan.flags);return;}
    /* Nonoverlapping tile runs. Commit only after a run writes: each next
       queried tile still contains its own pre-draw values. */
    for(unsigned y=clip.t;y<clip.b;){
        const unsigned bottom=tmnxZMin((y/TMNX_ZTH+1u)*TMNX_ZTH,clip.b);
        for(unsigned x=clip.l;x<clip.r;){
            const unsigned mode=tmnxZAt(m->ranges,x,y,m->depth,compare,true);
            unsigned right=tmnxZMin((x/TMNX_ZTW+1u)*TMNX_ZTW,clip.r);
            while(right<clip.r&&tmnxZAt(m->ranges,right,y,m->depth,compare,true)==mode)
                right=tmnxZMin(right+TMNX_ZTW,clip.r);
            paintDepthIndexSlice(m,(TmnxZRect){x,y,right,bottom},mode);
            x=right;
        }
        y=bottom;
    }
}
