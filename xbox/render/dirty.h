/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_DIRTY_PRESENT_PRIVATE_H
#define TMNX_DIRTY_PRESENT_PRIVATE_H
#include "presenter.h"
#include "rows.inl"
/* CPU-only cached RGB input, never compare a write-combining GPU destination.
   Bind to a single owning presenter. Call tmnxDirtyInvalidate after ANY other
   writer, mode loss/recreation, error/overlay, pointer or viewport ownership
   change. If not available, never enable this path. No allocation per frame. */
typedef struct{uint32_t prev[240][400];uint32_t*owner;unsigned pitch,valid;bool wide;uint32_t dirtySpans,emittedWords;} TmnxDirty;
static inline void tmnxDirtyInvalidate(TmnxDirty*q){if(q)q->valid=0;}
static inline int tmnxDirtyColorDiff(const uint32_t*a,const uint32_t*b){
 for(unsigned j=0;j<25;j++)if(((a[j]^b[j])&0x00ffffffu)!=0)return 1;
 return 0;
}
static inline bool tmnxDirtyPresent(TmnxDirty*q,TmnxScanout*s,uint32_t*dst,unsigned dp,const uint32_t*src,unsigned sp,unsigned w,unsigned h,bool clear){
 if(!q||!s)return false;
 if(!src||!dst||dp<640||sp<w||dp>UINT32_MAX/4/480||(h&&sp>UINT32_MAX/4/h)){
  q->valid=0;return false;}
 if(w!=400||h!=240){q->valid=0;return tmnxScanoutBlit(s,dst,dp,src,sp,w,h,clear);}
 if(!q->valid||q->owner!=dst||q->pitch!=dp||s->src_w!=w||s->src_h!=h||q->wide!=s->wide||s->fitted_wide!=s->wide||clear){
  q->valid=0;if(!tmnxScanoutBlit(s,dst,dp,src,sp,w,h,true))return false;
  for(unsigned i=0;i<240;i++)memcpy(q->prev[i],src+(size_t)i*sp,400*sizeof(uint32_t));
  q->owner=dst;q->pitch=dp;q->wide=s->wide;q->valid=1;q->dirtySpans=16*240;q->emittedWords=640*480;return true;}
 unsigned begin=0;q->dirtySpans=q->emittedWords=0;
 for(unsigned sy=0;sy<240;sy++){
  unsigned end=begin+1;while(end<s->h&&s->row[end]==sy)end++;
  const uint32_t*row=src+(size_t)sy*sp;uint32_t*old=q->prev[sy];
  unsigned changed=0;
  for(unsigned k=0;k<16;k++)if(tmnxDirtyColorDiff(old+25*k,row+25*k))changed|=1u<<k;
  if(changed){
   for(unsigned k=0;k<16;){
    if(!(changed&(1u<<k))){++k;continue;}
    unsigned j=k+1;while(j<16&&(changed&(1u<<j)))j++;
    const unsigned sx=25*k, ng=j-k;
    unsigned dx=40*k, output=40*ng;
    if(s->wide){
     /* 400->600 center sampling maps x to floor((2x+1)/3).
        A source span [sx,25*j) starts/ends at floor(3*source_x/2). */
     dx=3*sx/2;output=3*(25*j)/2-dx;
#ifdef TMNX_FIXED_SCANOUT_ROWS
     tmnxP3RowSpan(s->line+dx,row+sx,sx,25*ng);
#else
     for(unsigned x=dx;x<dx+output;x++)s->line[x]=tmnxScanoutXrgb(row[s->col[x]]);
#endif
    }else{
     tmnxP8Row(s->line+dx,row+sx,5*ng);
    }
    memcpy(old+sx,row+sx,25*ng*sizeof(*old));
    for(unsigned y=begin;y<end;y++)memcpy(dst+(size_t)(y+s->y)*dp+s->x+dx,s->line+dx,output*sizeof(*dst));
    q->dirtySpans+=ng;q->emittedWords+=output*(end-begin);k=j;
   }
  }
  begin=end;
 }
 return true;
}
#endif
