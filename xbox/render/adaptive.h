/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_ADAPTIVE_PRESENT_PRIVATE_H
#define TMNX_ADAPTIVE_PRESENT_PRIVATE_H
#include "dirty.h"
/* No scene, asset, player or filename checks. Sampling solely chooses between
   two complete, exact algorithms; it is never used as a reason to skip pixels. */
typedef struct {TmnxDirty d; uint32_t probe[16][400]; uint32_t*p;unsigned dp,live,dense,mode,lastProbe;bool wide;} TmnxAdaptive;
static inline void tmnxAdaptiveInvalidate(TmnxAdaptive*a){if(a){tmnxDirtyInvalidate(&a->d);a->live=0;}}
static inline bool tmnxAdaptivePresent(TmnxAdaptive*a,TmnxScanout*s,uint32_t*dst,unsigned dp,const uint32_t*src,unsigned sp,unsigned w,unsigned h,bool bars){
 if(!a||!s)return false;
 if(!src||!dst||dp<640||sp<w||dp>UINT32_MAX/4/480||(h&&sp>UINT32_MAX/4/h)){tmnxAdaptiveInvalidate(a);return false;}
 if(w!=400||h!=240){tmnxAdaptiveInvalidate(a);a->mode=0;return tmnxScanoutBlit(s,dst,dp,src,sp,w,h,bars);}
 bool first=!a->live||a->p!=dst||a->dp!=dp||s->src_w!=w||s->src_h!=h||a->wide!=s->wide||s->fitted_wide!=s->wide||bars;
 unsigned n=0;for(unsigned k=0;k<16;k++){
  unsigned sy=7+15*k;const uint32_t*in=src+(size_t)sy*sp;uint32_t*old=a->probe[k];
  if(!first)for(unsigned g=0;g<16;g++)n+=tmnxDirtyColorDiff(old+25*g,in+25*g);
  memcpy(old,in,400*sizeof(*in));}
 a->lastProbe=n;
 if(first){tmnxDirtyInvalidate(&a->d);a->dense=0;a->p=dst;a->dp=dp;a->wide=s->wide;a->live=1;}
 else if(!a->dense&&n>=184)a->dense=1;else if(a->dense&&n<=150)a->dense=0;
 if(!first&&a->dense){
  a->d.valid=0;a->d.dirtySpans=3840;a->d.emittedWords=s->w*s->h;a->mode=0;
  return tmnxScanoutBlit(s,dst,dp,src,sp,w,h,false);
 }
 const unsigned seed=!a->d.valid;a->mode=seed?2:1;
 return tmnxDirtyPresent(&a->d,s,dst,dp,src,sp,w,h,first);
}
#endif
