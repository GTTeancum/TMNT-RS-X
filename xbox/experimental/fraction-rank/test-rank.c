/* SPDX-License-Identifier: GPL-3.0-or-later
 * Synthetic ordered fragments only. No renderer, target, captures, or game data.
 */
#ifdef NDEBUG
#error "The synthetic control requires assertions"
#endif
#include <assert.h>
#include <stdio.h>
#include "../renderer/code/render/driver.h"
#include "fraction-rank.h"

_Static_assert(NVL_VERTEX_COMMANDS==224 && NVL_PALETTES==160, "Keep the checked packet limits");
static struct { uint64_t before[4]; FrRank mask; uint64_t after[4]; } scratch;
static NvlQueued q[NVL_VERTEX_COMMANDS];
static FrResult result;
static uint32_t palette[256]={0,0xff442211u,0x80ffffffu,0x80010001u,
                               0x55000000u,0xaa330000u,0x55fffefdu,0xff000000u};
static uint32_t used[8]={255};
typedef struct {unsigned calls,failAt;bool missing,badIndex;} Reader;

static bool same(void *p){
    Reader *r=p;
    return ++r->calls!=r->failAt;
}
static bool bind(void *p,unsigned i,const NvlQueued *packet,FrSource *src){
    if(((Reader*)p)->missing||packet!=q+i||packet->spec.pal>=NVL_PALETTES)return false;
    src->palette=palette;
    src->used=used;
    return true;
}
static bool sample(void *p,const NvlQueued *a,const FrSource *src,unsigned x,unsigned y,
                   unsigned *out,FrResult *m){
    (void)src;(void)m;
    assert(x<a->width&&y<a->height);
    *out=(3*x+5*y+a->spec.tex)&7u;
    if(a->format==NV2_A8)*out*=33;
    if(((Reader*)p)->badIndex)*out=256;
    return true;
}
static bool run(Reader *r,unsigned n,NvlSeed seed){
    const FrReader in={r,same,bind,sample};
    r->calls=0;
    bool ok=frRank(&scratch.mask,q,n,seed,&in,&result);
    for(unsigned i=0;i<4;i++){
        assert(scratch.before[i]==UINT64_C(0xb514c379d56f910b)+i);
        assert(scratch.after[i]==UINT64_C(0xe6720f376ebfa912)-i);
    }
    assert(ok==(result.reason==FR_OK));
    return ok;
}
/* Independent scalar oracle. For mirrored coordinates, reverse the screen
 * sample ordinal before using integer center arithmetic. */
static unsigned point(bool flip,unsigned i,unsigned n,unsigned dim){
    if(flip)i=n-1-i;
    return (2*i+1)*dim/(2*n);
}
static bool passes(unsigned f,unsigned value,unsigned threshold){
    switch(f){
        case NV2_CMP_ALWAYS:return true;
        case NV2_CMP_GT:return value>threshold;
        default:assert(f==NV2_CMP_GE);return value>=threshold;
    }
}
static uint32_t mix(uint32_t src,uint32_t dst,bool premultiplied,bool split){
    const unsigned a=src>>24;
    uint32_t out=0;
    for(unsigned offset=0;offset<32;offset+=8){
        unsigned u=((src>>offset)&255u)*(premultiplied?255u:a);
        unsigned v=((dst>>offset)&255u)*(255u-a);
        unsigned channel=split?(u+127)/255+(v+127)/255:(u+v+127)/255;
        out|=(channel>255?255:channel)<<offset;
    }
    return out;
}
static void controls(void){
    Reader rd={0};
    NvlSeed seed={0xff987654u,0};
    Nv2Draw d={.mask=NV2_MASK_C,.x0=0,.y0=0,.x1=400,.y1=240,.u1=1,.v1=1};
    q[0]=(NvlQueued){d,8,8,NV2_P8,NULL};
    for(unsigned i=0;i<4;i++){
        scratch.before[i]=UINT64_C(0xb514c379d56f910b)+i;
        scratch.after[i]=UINT64_C(0xe6720f376ebfa912)-i;
    }
    assert(!run(&rd,NVL_VERTEX_COMMANDS+1,seed)&&result.reason==FR_INPUT);
    rd.failAt=1;
    assert(!run(&rd,1,seed)&&result.reason==FR_EPOCH);
    rd=(Reader){.missing=true};
    assert(!run(&rd,1,seed)&&result.reason==FR_SOURCE);
    rd=(Reader){.badIndex=true};
    assert(!run(&rd,1,seed)&&result.reason==FR_SOURCE);
    rd=(Reader){0};
    q[0].spec.u0=NAN;
    assert(!run(&rd,1,seed)&&result.reason==FR_INPUT);
    q[0].spec=d;q[0].spec.x0=.25f;
    assert(!run(&rd,1,seed)&&result.reason==FR_INPUT);
    q[0].spec=d;q[0].spec.aRef=256;
    assert(!run(&rd,1,seed)&&result.reason==FR_INPUT);
    q[0].spec=d;q[0].spec.z24=1u<<24;
    assert(!run(&rd,1,seed)&&result.reason==FR_INPUT);
    for(unsigned i=0;i<4;i++){
        q[i]=q[0];q[i].spec=d;q[i].spec.mask=NV2_MASK_Z;q[i].spec.z24=i+1;
    }
    assert(!run(&rd,4,seed)&&result.reason==FR_DEPTH);
    uint32_t saved[8];memcpy(saved,palette,sizeof saved);
    for(unsigned i=0;i<4;i++)q[i].spec=d;
    for(unsigned i=0;i<8;i++)palette[i]=i%2?0xff888888u:0x80ffffffu;
    assert(!run(&rd,1,seed)&&result.reason==FR_WORK&&result.pastSourceReads==FR_MAX_INDEX);
    for(unsigned i=0;i<3;i++)q[i].spec.mask=NV2_MASK_Z;
    for(unsigned i=0;i<8;i++)palette[i]=0x80ffffffu;
    assert(!run(&rd,4,seed)&&result.reason==FR_WORK&&result.words==FR_MAX_WORDS);
    q[0].spec=d;q[1]=q[0];
    assert(!run(&rd,2,seed)&&result.reason==FR_PRIOR);
    assert(run(&rd,1,seed));
    rd.failAt=rd.calls; /* Lose the source after the final draw. */
    assert(!run(&rd,1,seed)&&result.reason==FR_EPOCH);
    rd=(Reader){0};
    for(unsigned i=0;i<8;i++)palette[i]=0x80010001u;
    assert(!run(&rd,1,seed)&&result.reason==FR_RGB);
    /* A provably hidden fragment must not force an RGB rejection. */
    q[0].spec.mask=NV2_MASK_Z;q[0].spec.z24=2;
    q[1].spec.zFunc=NV2_CMP_GT;q[1].spec.z24=2;
    assert(run(&rd,2,seed));
    q[1].spec.zFunc=NV2_CMP_GE;
    assert(!run(&rd,2,seed)&&result.reason==FR_RGB);
    memcpy(palette,saved,sizeof saved);
    for(unsigned i=0;i<NVL_VERTEX_COMMANDS;i++){
        q[i]=q[0];q[i].spec.x0=399;q[i].spec.y0=239;
    }
    assert(run(&rd,NVL_VERTEX_COMMANDS,seed));
}
static uint32_t rng=0x8c2af6b1u;
static unsigned nextValue(void){
    rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
    return rng;
}
static void ordered(void){
    unsigned admitted=0,rejected=0,unsafe=0;
    Reader rd={0};
    for(unsigned test=0;test<4096;test++){
        /* Include a 64-bit word seam and the final partial screen word. */
        unsigned x0=(test&1)?58:384,y0=(test&2)?0:236,n=1+nextValue()%16;
        unsigned z[64],exact[64],split[64];
        NvlSeed seed={test%5?0xff123456u:0x68123456u,0};
        for(unsigned i=0;i<64;i++){
            z[i]=0;exact[i]=split[i]=seed.rawColor;
        }
        for(unsigned j=0;j<n;j++){
            const bool swap=(nextValue()&1)!=0;
            const bool alphaOnly=nextValue()%7==0;
            unsigned mask=alphaOnly?NV2_MASK_Z:1+nextValue()%3;
            if(swap)mask|=NV2_SWAP_UV;
            if(nextValue()%4==0)mask|=8u;
            const unsigned l=nextValue()%16;
            const unsigned r=l+1+nextValue()%(16-l);
            const unsigned b=nextValue()%4;
            const unsigned h=b+1+nextValue()%(4-b);
            Nv2Draw a={.mask=mask,.x0=x0+l,.x1=x0+r,.y0=y0+b,.y1=y0+h};
            a.tex=nextValue()&7u;
            a.aFunc=nextValue()%3;
            a.aRef=nextValue()&255u;
            a.zFunc=nextValue()%3;
            a.z24=nextValue()%4;
            a.u0=(float)(nextValue()&1);a.v0=(float)(nextValue()&1);
            a.u1=1.f-a.u0;a.v1=1.f-a.v0;
            q[j]=(NvlQueued){a,swap?8:16,swap?16:8,alphaOnly?NV2_A8:NV2_P8,NULL};
            for(unsigned y=b;y<h;y++)for(unsigned x=l;x<r;x++){
                unsigned u=point(a.u0!=0,x-l,r-l,16),v=point(a.v0!=0,y-b,h-b,8);
                unsigned k=((swap?v:u)*3u+(swap?u:v)*5u+a.tex)&7u;
                unsigned argb=alphaOnly?(k*33u)<<24:palette[k],pos=y*16+x;
                if(!passes(a.aFunc,argb>>24,a.aRef)||!passes(a.zFunc,a.z24,z[pos]))continue;
                if(mask&NV2_MASK_Z)z[pos]=a.z24;
                if(mask&NV2_MASK_C){
                    exact[pos]=mix(argb,exact[pos],(mask&8)!=0,false);
                    split[pos]=mix(argb,split[pos],(mask&8)!=0,true);
                }
            }
        }
        if(!run(&rd,n,seed)){
            assert(result.reason==FR_PRIOR||result.reason==FR_RGB);
            ++rejected;
            unsafe+=memcmp(exact,split,sizeof exact)!=0;
            continue;
        }
        assert(!memcmp(exact,split,sizeof exact));
        ++admitted;
        const FrRank *rank=&scratch.mask;
        for(unsigned i=0;i<64;i++){
            unsigned y=y0+i/16,x=x0+i%16,word=x/64;
            uint64_t bit=UINT64_C(1)<<(x%64);
            if(!(rank->relevant[y][word]&bit))continue;
            unsigned k=!!(rank->z0[y][word]&bit)+2u*!!(rank->z1[y][word]&bit);
            assert(k<rank->count&&rank->rank[k]==z[i]);
            if(rank->opaque[y][word]&bit)assert(exact[i]>>24==255);
        }
    }
    assert(admitted&&rejected&&unsafe&&admitted+rejected==4096);
    printf("PASS: %u admitted, %u declined, %u final mismatches caught; no false admits\n",
           admitted,rejected,unsafe);
}
int main(void){controls();ordered();return 0;}
