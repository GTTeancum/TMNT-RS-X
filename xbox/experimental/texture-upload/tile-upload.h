/* SPDX-License-Identifier: GPL-3.0-or-later
 * Losslessly promote original 3DS Morton texture tiles to Xbox Morton P8/A8.
 * Source ownership was validated by the original game loader. Each 8x8 tile
 * has identical 6 low address bits on the two machines; only the tile order
 * changes. Burst whole WC lines instead of byte stores to scattered addresses.
 * No allocation, GPU target reads, format substitution, or game-specific key.
 */
#ifndef TMX_TILE_UPLOAD_H
#define TMX_TILE_UPLOAD_H
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stddef.h>
/* TmTd, td_block() are provided by the existing immutable SCX1 decoder. */
static inline unsigned tx_tile_axis(unsigned v,unsigned w,unsigned h,bool vert){
 unsigned bit=1,out=0;
 for(unsigned k=1;k<w||k<h;k<<=1){
  if(k<w){if(!vert&&(v&k))out|=bit;bit<<=1;}
  if(k<h){if(vert&&(v&k))out|=bit;bit<<=1;}
 }
 return out;
}
static inline bool tx_upload(uint8_t *dst,const uint8_t *src,const TmTd *td,unsigned w,unsigned h,bool l4,uint32_t used[8],void(*service)(void)){
 if(!dst||!src||!used||w<8||h<8||w>1024||h>1024||(w&(w-1))||(h&(h-1))||(td&&(l4||td->raw!=w*h)))return false;
 unsigned txoff[128];uint8_t scratch[64];uint8_t seen[256]={0};
 const uint8_t *scanned[64]={0}; /* skip a repeated identical immutable 8x8 tile's bitmap scan, not its copy */
 for(unsigned x=0;x<w;x+=8)txoff[x/8]=tx_tile_axis(x,w,h,false);
 for(unsigned y=0;y<h;y+=8){
  const unsigned ho=tx_tile_axis(y,w,h,true),sy=y*w;
  for(unsigned x=0;x<w;x+=8){
   const unsigned off=sy+x*8u;const uint8_t *v;bool new_colors=true;
   if(td){
    if(td->shift>=6){
     v=td_block(td,off)+(off&td->mask);uintptr_t a=(uintptr_t)v;
     unsigned key=(unsigned)(((a>>6)^(a>>12))&63u);
     new_colors=scanned[key]!=v;scanned[key]=v;
    }else{
     unsigned bytes=td->mask+1;
     for(unsigned i=0;i<64;i+=bytes)memcpy(scratch+i,td_block(td,off+i),bytes);
     v=scratch;
    }
   }else if(l4){
    const uint8_t *q=src+(off>>1);
    for(unsigned i=0;i<32;i++){uint8_t b=q[i];scratch[2*i]=b&15u;scratch[2*i+1]=b>>4;}
    v=scratch;
   }else v=src+off;
   if(new_colors)for(unsigned i=0;i<64;i++)seen[v[i]]=1;
   memcpy(dst+(ho|txoff[x/8]),v,64);
  }
  /* No audio-path changes. The previous implementation serviced once per 32 source rows. */
  if(service&&!(y&31u))service();
 }
 for(unsigned i=0;i<256;i++)if(seen[i])used[i>>5]|=1u<<(i&31);
 return true;
}
#endif
