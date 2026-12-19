/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

/* Include after sample.h. Scratch belongs to this draw only: never keep
 * texture, palette, or dictionary storage pointers across draws. */
enum { TMNX_INDEX_DIM = 1024, TMNX_INDEX_LOW_BITS = 9,
       TMNX_INDEX_LOW_MASK = (1u << TMNX_INDEX_LOW_BITS) - 1u };
typedef struct TmnxIndexBands {
    unsigned samples[TMNX_INDEX_DIM];
    unsigned xKeys[TMNX_INDEX_DIM];
    const uint8_t *blocks[TMNX_INDEX_DIM];
    unsigned count,rowKey;
} TmnxIndexBands;

static inline bool indexedBandsMap(TmnxIndexBands *b,const TmTd *dict,
                                   const unsigned *xOff,unsigned width) {
    unsigned previous=UINT32_MAX,count=0;
    for(unsigned x=0;x<width;x++){
        const unsigned offset=xOff[x],key=offset>>dict->shift;
        if(key!=previous){b->xKeys[count++]=key;previous=key;}
        b->samples[x]=((count-1u)<<TMNX_INDEX_LOW_BITS)|(offset&dict->mask);
    }
    b->count=count;
    b->rowKey=UINT32_MAX;
    /* No useful horizontal grouping in a heavily decimated map. */
    return count*4u<=width*3u;
}

/* Morton axes cannot share a set bit. The low bits interleave and
 * the coarse row starts on a power-of-two 8*texture-width boundary.
 * Splitting row+xOff into key and low bits cannot create a carry.
 * The proof holds even when the sampled axes are reflected or exchanged.
 * These helpers are integer-only for the isolated MMX translation unit. */
static inline __attribute__((always_inline)) unsigned indexedBandsRow(
    TmnxIndexBands *b,const TmTd *dict,unsigned row) {
    const unsigned key=row>>dict->shift;
    if(key!=b->rowKey){
        const uint8_t *rowKeys=dict->keys+key*dict->bytes;
        const uint8_t *data=dict->blocks;
        const unsigned shift=dict->shift;
        if(dict->bytes==1){
            for(unsigned i=0;i<b->count;i++)
                b->blocks[i]=data+((unsigned)rowKeys[b->xKeys[i]]<<shift);
        }else{
            for(unsigned i=0;i<b->count;i++){
                const uint8_t *q=rowKeys+b->xKeys[i]*2u;
                const unsigned id=(unsigned)q[0]|((unsigned)q[1]<<8);
                b->blocks[i]=data+(id<<shift);
            }
        }
        b->rowKey=key;
    }
    return row&dict->mask;
}
static inline __attribute__((always_inline)) unsigned indexedBandsSample(
    const TmnxIndexBands *b,unsigned rowLow,unsigned x) {
    const unsigned at=b->samples[x];
    return b->blocks[at>>TMNX_INDEX_LOW_BITS][rowLow+(at&TMNX_INDEX_LOW_MASK)];
}
