/* SPDX-License-Identifier: GPL-3.0-or-later
   Draw-local reuse of the validated compact indexed texture span plan.
   No expansion beyond one array of masked columns, no cross-draw caching.
   This is the same original order and all prior alpha/depth gates. */
typedef struct {
    const uint8_t *blocks[256];
    uint16_t lane[1024];
    unsigned rowBase;
} TmnxRowPlan;

static void tmnxRowPlanInit(TmnxRowPlan*p,const unsigned *off,unsigned n,const TmTd*m){
    p->rowBase=UINT32_MAX;
    for(unsigned x=0;x<n;++x)p->lane[x]=(uint16_t)(off[x]&m->mask);
}
static inline unsigned tmnxRowPlanUpdate(TmnxRowPlan*p,const TmTd*m,unsigned row,const TmnxPackedRun*r,unsigned n) {
    unsigned base=row&~m->mask;
    if(base!=p->rowBase){
        p->rowBase=base;
        for(unsigned k=0;k<n;++k)p->blocks[k]=td_block(m,base+((unsigned)r[k].dictionaryColumn<<m->shift));
    }
    return row&m->mask;
}
#define TMNX_PLAN_DRAW(NAME,CLIP) \
static void NAME(TmnxRowPlan*p,const TmTd*m,const uint32_t*pal,uint32_t*c,uint32_t*z, \
                 unsigned n,const TmnxPackedRun*runs,unsigned row,uint32_t depth){ \
    const unsigned sub=tmnxRowPlanUpdate(p,m,row,runs,n); \
    unsigned x=0; \
    for(unsigned k=0;k<n;k++){ \
        const uint8_t *block=p->blocks[k]+sub; \
        for(const unsigned end=runs[k].end;x<end;++x){ \
            const uint32_t src=pal[block[p->lane[x]]]; \
            if(!(CLIP))z[x]=depth; \
            if(src&UINT32_C(0x80000000)){c[x]=src;if(CLIP)z[x]=depth;} \
        } \
    } \
}
TMNX_PLAN_DRAW(tmnxPlanClipDepth,1)
TMNX_PLAN_DRAW(tmnxPlanWriteDepth,0)
#undef TMNX_PLAN_DRAW
