/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "raster-mmx.h"
#define TMNX_TD_VALIDATOR_ONLY
#include "sample.h"
#include "indexed-bands.h"
#include "pixel-math.h"
#include <mmintrin.h>

/* This object is integer-only and compiled without LTO. No float work,
 * callbacks, or libc while MMX is active. Keep one EMMS exit in each
 * exported function and keep unaligned pair access alias-safe. */
typedef struct __attribute__((packed,may_alias)){ __m64 value; } LanePair;
#define MMX_INLINE static inline __attribute__((always_inline))
MMX_INLINE __m64 laneLoad(const uint32_t *p){return ((const LanePair *)p)->value;}
MMX_INLINE void laneStore(uint32_t *p,__m64 v){((LanePair *)p)->value=v;}
MMX_INLINE __m64 laneSelect(__m64 use,__m64 on,__m64 off){
    return _mm_or_si64(_mm_and_si64(on,use),_mm_andnot_si64(use,off));
}
MMX_INLINE __m64 laneLessEq(__m64 a,__m64 b,__m64 all,__m64 sign){
    return _mm_xor_si64(_mm_cmpgt_pi32(_mm_xor_si64(a,sign),_mm_xor_si64(b,sign)),all);
}
MMX_INLINE __m64 div255Words(__m64 v){
    return _mm_srli_pi16(_mm_add_pi16(v,_mm_srli_pi16(v,8)),8);
}
MMX_INLINE __m64 blend2(__m64 dst,__m64 pre,__m64 factor,__m64 zero){
    __m64 lo=_mm_add_pi16(pre,_mm_mullo_pi16(_mm_unpacklo_pi8(dst,zero),factor));
    __m64 hi=_mm_add_pi16(pre,_mm_mullo_pi16(_mm_unpackhi_pi8(dst,zero),factor));
    return _mm_packs_pu16(div255Words(lo),div255Words(hi));
}
MMX_INLINE unsigned mmxIndex(const uint8_t *tex,const TmTd *dict,unsigned offset) {
    return dict?td_byte(dict,offset):tex[offset];
}
#undef MMX_INLINE

void tmnxMmxIndexed(const uint8_t *tex,const TmTd *dict,const uint32_t *pal,
    uint32_t *color,uint32_t *z,unsigned stride,unsigned width,unsigned height,
    const unsigned *xOff,const unsigned *rowMap,TmnxIndexBands *bands,
#ifdef TMNX_TILE_DEPTH
    unsigned bandX,
#endif
    uint32_t vDepth,uint32_t zMax,
    unsigned alphaReq,bool useZ,bool writeC)
{
    const __m64 all=_mm_set1_pi32(-1),sgn=_mm_set1_pi32((int)0x80000000u);
    const __m64 newZ=_mm_set1_pi32(vDepth),lim=_mm_set1_pi32(zMax);
    /* In the band/no-depth-test variation only write changing color.
     * Transparent samples still write depth when zero alpha is accepted. */
#ifdef TMNX_TILE_DEPTH
#define TMNX_LANE_X(X) (bandX+(X))
#else
#define TMNX_LANE_X(X) (X)
#endif
#define TMNX_LANE_TEX(BAND,X) ((BAND)?indexedBandsSample(bands,rowLow,TMNX_LANE_X(X)):mmxIndex(tex,dict,row+xOff[(X)]))
#define TMNX_LANE_INDEX(TEST,CLIP,COLOR,BAND) do { \
    for(unsigned y=0;y<height;y++){ \
        const unsigned row=rowMap[y]; \
        const unsigned rowLow=(BAND)?indexedBandsRow(bands,dict,row):0u; \
        uint32_t *dp=z+y*stride,*cp=color+y*stride; \
        unsigned x=0; \
        for(;x+1<width;x+=2){ \
            const uint32_t c0=pal[TMNX_LANE_TEX(BAND,x)],c1=pal[TMNX_LANE_TEX(BAND,x+1)]; \
            if((BAND)&&!(TEST)){ \
                if(!(CLIP))laneStore(dp+x,newZ); \
                if((c0&c1)&0x80000000u){ \
                    if(CLIP)laneStore(dp+x,newZ); \
                    if(COLOR)laneStore(cp+x,_mm_set_pi32(c1,c0)); \
                }else if(c0>>31){ \
                    if(CLIP)dp[x]=vDepth; \
                    if(COLOR)cp[x]=c0; \
                }else if(c1>>31){ \
                    if(CLIP)dp[x+1]=vDepth; \
                    if(COLOR)cp[x+1]=c1; \
                } \
            }else{ \
                __m64 old=(TEST)?laneLoad(dp+x):all; \
                __m64 ok=(TEST)?laneLessEq(old,lim,all,sgn):all; \
                __m64 pix=_mm_set_pi32(c1,c0),opaque=_mm_srai_pi32(pix,31); \
                __m64 dz=(CLIP)?_mm_and_si64(ok,opaque):ok; \
                laneStore(dp+x,((TEST)||(CLIP))?laneSelect(dz,newZ,(TEST)?old:laneLoad(dp+x)):newZ); \
                if(COLOR)laneStore(cp+x,laneSelect(_mm_and_si64(ok,opaque),pix,laneLoad(cp+x))); \
            } \
        } \
        if(x<width&&(!(TEST)||dp[x]<=zMax)){ \
            const uint32_t src=pal[TMNX_LANE_TEX(BAND,x)];const bool opaque=src>>24; \
            if(!(CLIP)||opaque){dp[x]=vDepth;if(COLOR&&opaque)cp[x]=src;} \
        } \
    } \
}while(0)
#define TMNX_LANE_CLIP(TEST,COLOR,BAND) do {if(alphaReq){TMNX_LANE_INDEX(TEST,1,COLOR,BAND);}else{TMNX_LANE_INDEX(TEST,0,COLOR,BAND);}}while(0)
#define TMNX_LANE_STATE(BAND) do { \
    if(useZ){if(writeC){TMNX_LANE_CLIP(1,1,BAND);}else{TMNX_LANE_CLIP(1,0,BAND);}} \
    else {if(writeC){TMNX_LANE_CLIP(0,1,BAND);}else{TMNX_LANE_CLIP(0,0,BAND);}} \
}while(0)
    if(bands){TMNX_LANE_STATE(1);}else{TMNX_LANE_STATE(0);}
#undef TMNX_LANE_STATE
#undef TMNX_LANE_CLIP
#undef TMNX_LANE_INDEX
#undef TMNX_LANE_TEX
#undef TMNX_LANE_X
    _mm_empty();
}

#if defined(TMNX_TILE_DEPTH) && defined(TMNX_COOKED_BAND_SWEEP)
#include "indexed-sweep.h"
/* One ascending walk of the original mapped rows across all spans in a
 * 16x8 band. Pointers and plan never escape this one draw. Completely failed
 * pairs have no texture/palette fetch, no color read and no destination store. */
void tmnxMmxIndexedBandSweep(const TmTd *dict,const uint32_t *pal,
    uint32_t *color,uint32_t *z,unsigned stride,const unsigned *rowMap,
    TmnxIndexBands *bands,const TmnxZIndexSweep *sweep,
    uint32_t depth,uint32_t zMax,bool cut)
{
    const __m64 fillZ=_mm_set1_pi32((int)depth);
    unsigned top=0;
#define TMNX_SWEEP_SPAN(TEST,WRITE,CUT) do{ \
    for(;x+1u<right;x+=2u){ \
        const bool p0=!(TEST)||dp[x]<=zMax; \
        const bool p1=!(TEST)||dp[x+1u]<=zMax; \
        if(!p0&&!p1)continue; \
        const uint32_t c0=p0?pal[indexedBandsSample(bands,rowLow,x)]:0u; \
        const uint32_t c1=p1?pal[indexedBandsSample(bands,rowLow,x+1u)]:0u; \
        const bool a0=(c0>>31)!=0,a1=(c1>>31)!=0; \
        if(WRITE){ \
            const bool q0=(CUT)?a0:p0,q1=(CUT)?a1:p1; \
            if(q0&&q1)laneStore(dp+x,fillZ); \
            else if(q0)dp[x]=depth; \
            else if(q1)dp[x+1u]=depth; \
        } \
        if(a0&&a1)laneStore(cp+x,_mm_set_pi32((int)c1,(int)c0)); \
        else if(a0)cp[x]=c0; \
        else if(a1)cp[x+1u]=c1; \
    } \
    if(x<right&&(!(TEST)||dp[x]<=zMax)){ \
        const uint32_t c=pal[indexedBandsSample(bands,rowLow,x)]; \
        if((WRITE)&&(!(CUT)||(c>>31)))dp[x]=depth; \
        if(c>>31)cp[x]=c; \
    } \
}while(0)
#define TMNX_SWEEP_CUT(TEST,WRITE) do{ \
    if(cut){TMNX_SWEEP_SPAN(TEST,WRITE,1);} \
    else {TMNX_SWEEP_SPAN(TEST,WRITE,0);} \
}while(0)
    for(unsigned j=0;j<sweep->count;j++){
        const TmnxZSweepBand b=sweep->band[j];
        const unsigned end=(unsigned)b.first+b.count;
        const TmnxZSweepRun *runs=sweep->run;
        /* A completely rejected band does not decode a dictionary row. */
        unsigned first=b.first,left=0;
        while(first<end&&(runs[first].flags&TMNX_ZREJECT))left=runs[first++].end;
        for(unsigned y=top;first<end&&y<b.end;y++){
            const unsigned rowLow=indexedBandsRow(bands,dict,rowMap[y]);
            uint32_t *cp=color+y*stride,*dp=z+y*stride;
            unsigned start=left;
            for(unsigned i=first;i<end;i++){
                const unsigned right=runs[i].end,flags=runs[i].flags;
                unsigned x=start;
                start=right;
                if(flags&TMNX_ZREJECT)continue;
                if(flags&TMNX_ZTEST){
                    if(flags&TMNX_ZWRITE){TMNX_SWEEP_CUT(1,1);}
                    else{TMNX_SWEEP_CUT(1,0);}
                }else if(flags&TMNX_ZWRITE){TMNX_SWEEP_CUT(0,1);}
                else{TMNX_SWEEP_CUT(0,0);}
            }
        }
        top=b.end;
    }
#undef TMNX_SWEEP_CUT
#undef TMNX_SWEEP_SPAN
    _mm_empty();
}
#endif

#ifdef TMNX_TILE_DEPTH
void tmnxMmxIndexedColor(const uint8_t *tex,const TmTd *dict,const uint32_t *pal,
    uint32_t *color,unsigned stride,unsigned width,unsigned height,
    const unsigned *xOff,const unsigned *rowMap,TmnxIndexBands *bands,unsigned bandX)
{
    /* Zero alpha never changes color; every other alpha is 255. The
       caller proves depth passes and that Z stores are idempotent. */
#define TMNX_COLOR_SAMPLE(BAND,X) ((BAND)?indexedBandsSample(bands,low,bandX+(X)):mmxIndex(tex,dict,row+xOff[(X)]))
#define TMNX_COLOR_ROWS(BAND) do { \
    for(unsigned y=0;y<height;y++){ \
        const unsigned row=rowMap[y]; \
        const unsigned low=(BAND)?indexedBandsRow(bands,dict,row):0u; \
        uint32_t *out=color+y*stride; \
        unsigned x=0; \
        for(;x+1<width;x+=2){ \
            const uint32_t c0=pal[TMNX_COLOR_SAMPLE(BAND,x)],c1=pal[TMNX_COLOR_SAMPLE(BAND,x+1)]; \
            if((c0&c1)&0x80000000u)laneStore(out+x,_mm_set_pi32(c1,c0)); \
            else if(c0>>31)out[x]=c0; \
            else if(c1>>31)out[x+1]=c1; \
        } \
        if(x<width){const uint32_t c=pal[TMNX_COLOR_SAMPLE(BAND,x)];if(c>>31)out[x]=c;} \
    } \
}while(0)
    if(bands){TMNX_COLOR_ROWS(1);}else{TMNX_COLOR_ROWS(0);}
#undef TMNX_COLOR_ROWS
#undef TMNX_COLOR_SAMPLE
    _mm_empty();
}
#endif

void tmnxMmxDepthSpan(uint32_t *z,unsigned n,uint32_t lim,uint32_t depth,bool test){
    unsigned i=0;
    if(n>=12){
        const __m64 sgn=_mm_set1_pi32((int)0x80000000u),all=_mm_set1_pi32(-1);
        const __m64 v=_mm_set1_pi32(depth),max=_mm_set1_pi32(lim);
        if(test)for(;i+1<n;i+=2){
            const __m64 old=laneLoad(z+i);
            laneStore(z+i,laneSelect(laneLessEq(old,max,all,sgn),v,old));
        }else for(;i+1<n;i+=2)laneStore(z+i,v);
    }
    if(test)for(;i<n;i++) {if(z[i]<=lim)z[i]=depth;}
    else for(;i<n;i++)z[i]=depth;
    _mm_empty();
}

void tmnxMmxSolid(uint32_t *color,uint32_t *z,unsigned stride,unsigned width,
    unsigned height,uint32_t vDepth,uint32_t rgba,uint32_t zMax,bool useZ,bool writeZ)
{
    const int n=(int)width;
    const unsigned a=rgba>>24;
    __m64 zz=_mm_set1_pi32((int)vDepth),lim=_mm_set1_pi32((int)zMax);
    __m64 fill=_mm_set1_pi32((int)rgba);
    __m64 zero=_mm_setzero_si64(), factor=_mm_set1_pi16((short)(255-a));
    __m64 pre=_mm_add_pi16(_mm_mullo_pi16(_mm_unpacklo_pi8(fill,zero),_mm_set1_pi16((short)a)),_mm_set1_pi16(128));
    for(unsigned y=0;y<height;y++){
        uint32_t *c=color+y*stride,*dp=writeZ||useZ?z+y*stride:NULL;
        int x=0;
        if(!useZ){
            if(writeZ)for(;x+1<n;x+=2)laneStore(dp+x,zz);
            if(writeZ&&x<n)dp[x]=vDepth;
            x=0;
            if(a==255){for(;x+1<n;x+=2)laneStore(c+x,fill);}
            else if(a){for(;x+1<n;x+=2)laneStore(c+x,blend2(laneLoad(c+x),pre,factor,zero));}
            else continue;
            for(;x<n;x++)c[x]=blendNormal(rgba,c[x]);
        }else {
            for(;x+1<n;x+=2){
                /* Real renderer depth is 24-bit in uint32 slots. The
                   existing signed pair compare is exact over that range. */
                __m64 fail=_mm_cmpgt_pi32(laneLoad(dp+x),lim);
                uint32_t fail2[2];laneStore(fail2,fail);
                if(!fail2[0]&&!fail2[1]){
                    if(writeZ)laneStore(dp+x,zz);
                    if(a)laneStore(c+x,a==255?fill:blend2(laneLoad(c+x),pre,factor,zero));
                }else{
                    if(!fail2[0]){
                        if(writeZ)dp[x]=vDepth;
                        if(a)c[x]=blendNormal(rgba,c[x]);
                    }
                    if(!fail2[1]){
                        if(writeZ)dp[x+1]=vDepth;
                        if(a)c[x+1]=blendNormal(rgba,c[x+1]);
                    }
                }
            }
            if(x<n&&dp[x]<=zMax){
                if(writeZ)dp[x]=vDepth;
                if(a)c[x]=blendNormal(rgba,c[x]);
            }
        }
    }
    _mm_empty();
}

#ifdef TMNX_FLAT_SHADOW_LANES
/* Always called past the original FP shader coordinate setup. Direct and
 * cooked L8 sample the same Morton sums; the ordinary dictionary-band
 * experiment is not needed for these fully tinted draws. */
static inline __attribute__((always_inline))
uint32_t blackFromAlpha(unsigned a,unsigned va)
{
    const unsigned n=a*va+128u;
    return ((n+(n>>8))>>8)<<24;
}

void tmnxMmxFlatShadow(const uint8_t *tex,const TmTd *dict,const uint32_t *pal,
    uint32_t *color,uint32_t *z,unsigned stride,unsigned width,unsigned height,
    const unsigned *xOff,const unsigned *rowMap,uint32_t depth,uint32_t zMax,
    unsigned vertexAlpha,bool useZ,bool writeC)
{
    const __m64 depthPair=_mm_set1_pi32((int)depth);
    const __m64 zero=_mm_setzero_si64(),factor=_mm_set1_pi16((short)(255u-vertexAlpha));
    const __m64 src=_mm_set1_pi32((int)(vertexAlpha<<24));
    const __m64 pre=_mm_add_pi16(_mm_mullo_pi16(_mm_unpacklo_pi8(src,zero),
                                _mm_set1_pi16((short)vertexAlpha)),_mm_set1_pi16(128));
    /* A raw alpha of 1 already gives a positive mul8 result when va >= 128.
       Thus for the original alpha > 0 gate, restore only needs coverage.
       For colored pixels with any non-opaque source, use exact scalar math. */
#define TMNX_BLACK_ROWS(TEST,COLOR) do { \
    for(unsigned y=0;y<height;y++){ \
        const unsigned row=rowMap[y]; \
        uint32_t *dp=z+y*stride,*cp=(COLOR)?color+y*stride:NULL; \
        unsigned x=0; \
        for(;x+1<width;x+=2){ \
            const bool p0=!(TEST)||dp[x]<=zMax,p1=!(TEST)||dp[x+1]<=zMax; \
            const unsigned a0=p0?pal[mmxIndex(tex,dict,row+xOff[x])]>>24:0u; \
            const unsigned a1=p1?pal[mmxIndex(tex,dict,row+xOff[x+1])]>>24:0u; \
            if(a0&&a1&&(!(COLOR)||(a0==255&&a1==255))){ \
                laneStore(dp+x,depthPair); \
                if(COLOR)laneStore(cp+x,blend2(laneLoad(cp+x),pre,factor,zero)); \
            }else { \
                if(a0){dp[x]=depth;if(COLOR)cp[x]=blendNormal(blackFromAlpha(a0,vertexAlpha),cp[x]);} \
                if(a1){dp[x+1]=depth;if(COLOR)cp[x+1]=blendNormal(blackFromAlpha(a1,vertexAlpha),cp[x+1]);} \
            } \
        } \
        if(x<width&&(!(TEST)||dp[x]<=zMax)){ \
            const unsigned a=pal[mmxIndex(tex,dict,row+xOff[x])]>>24; \
            if(a){dp[x]=depth;if(COLOR)cp[x]=blendNormal(blackFromAlpha(a,vertexAlpha),cp[x]);} \
        } \
    } \
}while(0)
    if(writeC){
        if(useZ){TMNX_BLACK_ROWS(1,1);}else{TMNX_BLACK_ROWS(0,1);}
    }else{
        if(useZ){TMNX_BLACK_ROWS(1,0);}else{TMNX_BLACK_ROWS(0,0);}
    }
#undef TMNX_BLACK_ROWS
    _mm_empty();
}
#endif
