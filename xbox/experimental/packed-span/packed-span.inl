/* SPDX-License-Identifier: GPL-3.0-or-later
   Cache exact immutable dictionary addresses over a nearest indexed sprite
   span. Palette test occurs in the existing binary-alpha lane caller. Only
   axis-aligned/no-depth-read/write-color draws enter this variant; all
   untouched material, ordering, and depth paths use the reference.
   This is draw-local work, not a resident unpacking cache. */
typedef struct {uint16_t end, dictionaryColumn;} TmnxPackedRun;

static bool tmnxPackedRuns(const TmTd*m,unsigned textureWidth,const unsigned*col,unsigned w,
                           TmnxPackedRun*dst,unsigned*count){
    const unsigned band=textureWidth*8u;
    if(m->shift<3u||m->shift>9u||(band&m->mask)||w<32||w>1024||textureWidth<8||textureWidth>1024||(textureWidth&(textureWidth-1u)))return false;
    unsigned run=0,prior=UINT32_MAX;
    for(unsigned x=0;x<w;++x) {
        if(col[x]>=band)return false; /* preserves full reference on unusual/invalid experimental map */
        unsigned id=col[x]>>m->shift;
        if(id!=prior){
            if(run>=256)return false;
            if(run)dst[run-1].end=(uint16_t)x;
            dst[run++].dictionaryColumn=(uint16_t)id;prior=id;
        }
    }
    dst[run-1].end=(uint16_t)w;*count=run;return true;
}
static inline const uint8_t *tmnxExactPackedRun(const TmTd *m,unsigned row,unsigned colKey) {
    /* The low six Morton bits of tiledY and tiledX are disjoint; all
       higher tiledY bits (the band step) are disjoint from all tiledX
       bits because the texture width is a power of two. Splitting at
       any allowed dictionary shift preserves zero carry. */
    return td_block(m,(row&~m->mask)+(colKey<<m->shift))+(row&m->mask);
}
#define TMNX_PACKED_SPANS(NAME,CLIP) \
static void NAME(const TmTd*m,const uint32_t*pal,uint32_t*c,uint32_t*z, \
                  unsigned n,unsigned mask,const unsigned*off, \
                  const TmnxPackedRun*runs,unsigned row,uint32_t depth) { \
    unsigned x=0; \
    for(unsigned k=0;k<n;++k) { \
        const uint8_t *p=tmnxExactPackedRun(m,row,runs[k].dictionaryColumn); \
        for(const unsigned end=runs[k].end;x<end;++x) { \
            uint32_t src=pal[p[off[x]&mask]]; \
            if(!CLIP)z[x]=depth; \
            if(src&UINT32_C(0x80000000)){c[x]=src;if(CLIP)z[x]=depth;} \
        } \
    } \
}
TMNX_PACKED_SPANS(tmnxPackedDrawZeroAlphaDepth,0)
TMNX_PACKED_SPANS(tmnxPackedDrawAlphaDepthClip,1)
#undef TMNX_PACKED_SPANS
