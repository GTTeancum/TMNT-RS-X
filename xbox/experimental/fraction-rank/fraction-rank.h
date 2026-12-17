/* SPDX-License-Identifier: GPL-3.0-or-later
 * Whole, private admission only. No destination read, game state, or GPU.
 * Include after the pinned wire.h and driver.h definitions. */
#ifndef TMNX_PRIVATE_FR_RANK_H
#define TMNX_PRIVATE_FR_RANK_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
enum { FR_W=400,FR_H=240,FR_WORDS=(FR_W+63)/64,FR_Z=4,
       FR_MAX_INDEX=32768,FR_MAX_WORDS=4096,FR_MAX_COLOR_CMP=32768,
       FR_OPAQUE=1,FR_FRAC=2,FR_BADRGB=4,FR_ALPHA=8 };
typedef struct {
    uint64_t relevant[FR_H][FR_WORDS],z0[FR_H][FR_WORDS],z1[FR_H][FR_WORDS],opaque[FR_H][FR_WORDS];
    uint32_t rank[FR_Z];
    unsigned count;
} FrRank;
typedef struct {
    const uint32_t *palette,*used;
    const void *owner,*packed;
    bool solid;
} FrSource;
typedef struct {
    unsigned pastSourceReads,words,colorCompares,rankCount;
    unsigned reason;
} FrResult;
enum { FR_OK=0,FR_INPUT=1,FR_EPOCH=2,FR_DEPTH=3,FR_SOURCE=4,
       FR_WORK=5,FR_RGB=6,FR_PRIOR=7 };
typedef struct {
    void *ctx;
    bool (*same)(void*);
    bool (*bind)(void*,unsigned,const NvlQueued*,FrSource*);
    bool (*index)(void*,const NvlQueued*,const FrSource*,unsigned,unsigned,unsigned*,FrResult*);
} FrReader;
static inline bool frNo(FrResult*m,unsigned why){m->reason=why;return false;}
static inline uint64_t frRange(unsigned a,unsigned b,unsigned word){
    const unsigned l=word*64u,r=l+64u;
    if(a>=r||b<=l||a>=b)return 0;
    if(a<l)a=l;
    if(b>r)b=r;
    return (UINT64_MAX<<(a-l))&(b==r?UINT64_MAX:(UINT64_C(1)<<(b-l))-1u);
}
static inline bool frTest(unsigned op,unsigned a,unsigned b){
    return op==NV2_CMP_ALWAYS||(op==NV2_CMP_GE?a>=b:a>b);
}
static inline bool frRgb(uint32_t c,unsigned a){
    return !(((c&255u)*a)%255u||(((c>>8)&255u)*a)%255u||(((c>>16)&255u)*a)%255u);
}
static inline unsigned frClass(const Nv2Draw*d,uint32_t c){
    const unsigned a=c>>24;
    if(!frTest(d->aFunc,a,d->aRef))return 0;
    if(!(d->mask&NV2_MASK_C)||!a)return FR_ALPHA;
    if(a==255u)return FR_ALPHA|FR_OPAQUE;
    if(d->mask&8u)return FR_ALPHA; /* This class still requires separate premult proof upstream. */
    return FR_ALPHA|FR_FRAC|(frRgb(c,a)?0:FR_BADRGB);
}
static inline bool frDescriptor(const NvlQueued*q){
    const Nv2Draw*d=&q->spec;
    // Every signed/NaN check is made before any conversion to an array index.
    if(!(d->x0>=0.f&&d->x1>d->x0&&d->x1<=FR_W&&d->y0>=0.f&&
         d->y1>d->y0&&d->y1<=FR_H)||
       d->x0!=(float)(unsigned)d->x0||d->x1!=(float)(unsigned)d->x1||
       d->y0!=(float)(unsigned)d->y0||d->y1!=(float)(unsigned)d->y1||
       !isfinite(d->u0)||!isfinite(d->u1)||!isfinite(d->v0)||!isfinite(d->v1)||
       fabsf(d->u0)>=64.f||fabsf(d->u1)>=64.f||fabsf(d->v0)>=64.f||fabsf(d->v1)>=64.f||
       (d->mask&~15u)||d->aFunc>NV2_CMP_GT||d->aRef>255u||d->zFunc>NV2_CMP_GT||d->z24>0xffffffu||
       q->width<8u||q->width>1024u||q->height<8u||q->height>1024u||
       (q->width&(q->width-1u))||(q->height&(q->height-1u))||
       (q->format!=NV2_A8&&q->format!=NV2_P8)||
       (q->format==NV2_A8&&(d->mask&NV2_MASK_C)))return false;
    return true;
}
static inline unsigned frPoint(float a,float b,unsigned i,unsigned n,unsigned dim){
    const double v=((double)a+((double)b-a)*(((double)i+0.5)/n))*dim;
    return v<0.?0u:v>=dim?dim-1u:(unsigned)v;
}
static inline unsigned frFind(const FrRank*r,unsigned z){
    for(unsigned i=0;i<r->count;i++)if(r->rank[i]==z)return i;
    return FR_Z;
}
static inline bool frMap(const Nv2Draw*d,const FrSource*s,unsigned fmt,uint8_t *map,unsigned *any,unsigned *all){
    *any=0;*all=15u;
    memset(map,0,256u);
    if(fmt==NV2_A8){
        if(!frTest(d->aFunc,255u,d->aRef)){*all=0;return true;}
        if(frTest(d->aFunc,0u,d->aRef)){memset(map,FR_ALPHA,256u);*all=*any=FR_ALPHA;return true;}
        for(unsigned i=0;i<256;i++)map[i]=(uint8_t)frClass(d,i<<24);
        *any=FR_ALPHA;*all=0;return true;
    }
    if(!s->palette)return false;
    if(s->solid){*any=*all=map[0]=(uint8_t)frClass(d,s->palette[0]);return true;}
    if(!s->used)return false;
    bool found=false;
    for(unsigned w=0;w<8;w++)
        for(unsigned bits=s->used[w];bits;bits&=bits-1){
             const unsigned i=w*32u+(unsigned)__builtin_ctz(bits);
             map[i]=(uint8_t)frClass(d,s->palette[i]);*any|=map[i];*all&=map[i];found=true;
        }
    return found;
}
static bool frRank(FrRank*r,const NvlQueued*q,unsigned n,NvlSeed seed,const FrReader *feed,FrResult*m){
    if(!m)return false;
    *m=(FrResult){0};
    if(!r||!q||n>NVL_VERTEX_COMMANDS||seed.canonicalD24>0xffffffu||
       !feed||!feed->same||!feed->bind||!feed->index)return frNo(m,FR_INPUT);
    if(!feed->same(feed->ctx))return frNo(m,FR_EPOCH);
    memset(r,0,sizeof *r);r->rank[r->count++]=seed.canonicalD24;
    if(seed.rawColor>>24==255u)memset(r->opaque,0xff,sizeof r->opaque);
    for(unsigned i=0;i<n;i++){
        const Nv2Draw*d=&q[i].spec;
        if(!frDescriptor(q+i))return frNo(m,FR_INPUT);
        if(!feed->same(feed->ctx))return frNo(m,FR_EPOCH);
        FrSource s={0};
        if(!feed->bind(feed->ctx,i,q+i,&s))return frNo(m,FR_SOURCE);
        if((d->mask&NV2_MASK_Z)&&frFind(r,d->z24)==FR_Z){
            if(r->count>=FR_Z)return frNo(m,FR_DEPTH);
            r->rank[r->count++]=d->z24;
        }
        if(!(d->mask&NV2_MASK_C)||(d->mask&8u))continue;
        uint8_t map[256];unsigned any,all;
        if(!frMap(d,&s,q[i].format,map,&any,&all))return frNo(m,FR_SOURCE);
        if(!(any&FR_FRAC))continue;
        const unsigned l=(unsigned)d->x0,h=(unsigned)d->x1;
        for(unsigned y=(unsigned)d->y0;y<(unsigned)d->y1;y++)for(unsigned w=l/64;w*64<h;w++)
            r->relevant[y][w]|=frRange(l,h,w);
    }
    m->rankCount=r->count;
    for(unsigned i=0;i<n;i++){
        const NvlQueued*t=q+i;const Nv2Draw*d=&t->spec;
        const bool swap=(d->mask&NV2_SWAP_UV)!=0, depth=(d->mask&NV2_MASK_Z)!=0;
        if(!feed->same(feed->ctx))return frNo(m,FR_EPOCH);
        FrSource s={0};
        if(!feed->bind(feed->ctx,i,t,&s))return frNo(m,FR_SOURCE);
        uint8_t map[256];unsigned any,all;
        if(!frMap(d,&s,t->format,map,&any,&all))return frNo(m,FR_SOURCE);
        if(!(any&FR_ALPHA)||(!depth&&!(any&(FR_OPAQUE|FR_FRAC))))continue;
        if(!depth){all&=~FR_ALPHA;any&=~FR_ALPHA;}
        const unsigned k=depth?frFind(r,d->z24):0;
        if(k>=FR_Z)return frNo(m,FR_DEPTH);
        const unsigned l=(unsigned)d->x0,h=(unsigned)d->x1,y0=(unsigned)d->y0,y1=(unsigned)d->y1;
        unsigned aIdx[FR_W];const unsigned dx=swap?t->height:t->width,dy=swap?t->width:t->height;
        if(all!=any)for(unsigned x=l;x<h;x++)aIdx[x]=frPoint(d->u0,d->u1,x-l,h-l,dx);
        unsigned accepts=0;
        for(unsigned j=0;j<r->count;j++)if(frTest(d->zFunc,d->z24,r->rank[j]))accepts|=1u<<j;
        for(unsigned y=y0;y<y1;y++){
            unsigned v=all==any?0:frPoint(d->v0,d->v1,y-y0,y1-y0,dy);
            for(unsigned w=l/64;w*64<h;w++){
                uint64_t line=r->relevant[y][w]&frRange(l,h,w);
                if(!line)continue;
                if(m->words>=FR_MAX_WORDS)return frNo(m,FR_WORK);
                ++m->words;
                if(d->zFunc!=NV2_CMP_ALWAYS){
                    const uint64_t p=r->z0[y][w],q0=r->z1[y][w];
                    uint64_t mask=0;
                    if(accepts&1u)mask|=~p&~q0;
                    if(accepts&2u)mask|=p&~q0;
                    if(accepts&4u)mask|=~p&q0;
                    if(accepts&8u)mask|=p&q0;
                    line&=mask;
                }
                if(!line)continue;
                uint64_t zap=0,full=0,frac=0,bad=0;
                if(all==any){
                    if(all&FR_ALPHA)zap=line;
                    if(all&FR_OPAQUE)full=line;
                    if(all&FR_FRAC)frac=line;
                    if(all&FR_BADRGB)bad=line;
                }else for(uint64_t left=line;left;left&=left-1u){
                    const unsigned bit=(unsigned)__builtin_ctzll(left),x=w*64+bit,a=aIdx[x];
                    const uint64_t one=UINT64_C(1)<<bit;
                    unsigned ix=0;
                    if(m->pastSourceReads>=FR_MAX_INDEX)return frNo(m,FR_WORK);
                    ++m->pastSourceReads;
                    if(!feed->index(feed->ctx,t,&s,swap?v:a,swap?a:v,&ix,m)||ix>255u)return frNo(m,m->reason==FR_WORK?FR_WORK:FR_SOURCE);
                    if(t->format==NV2_P8&&(s.solid?ix!=0u:(!s.used||!(s.used[ix>>5]&(1u<<(ix&31u))))))return frNo(m,FR_SOURCE);
                    const unsigned cls=map[ix];
                    if(cls&FR_ALPHA)zap|=one;
                    if(cls&FR_OPAQUE)full|=one;
                    if(cls&FR_FRAC)frac|=one;
                    if(cls&FR_BADRGB)bad|=one;
                }
                if(bad)return frNo(m,FR_RGB);
                if(frac&~r->opaque[y][w])return frNo(m,FR_PRIOR);
                r->opaque[y][w]=(r->opaque[y][w]|full)&~frac;
                if(depth){
                    if(k&1u)r->z0[y][w]|=zap;else r->z0[y][w]&=~zap;
                    if(k&2u)r->z1[y][w]|=zap;else r->z1[y][w]&=~zap;
                }
            }
        }
    }
    return feed->same(feed->ctx)||frNo(m,FR_EPOCH);
}
#endif

