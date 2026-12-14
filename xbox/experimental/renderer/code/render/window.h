/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMX_L8_WINDOW_H
#define TMX_L8_WINDOW_H
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
/* include the existing immutable TmTd and exact tx_tile_axis before this file */
typedef struct { unsigned x,y,w,h; } TxWindow;
static inline bool tmxWindowDim(unsigned d){return d>=8&&d<=1024&&!(d&(d-1));}
static inline bool tmxWindowRange(unsigned lo,unsigned hi,unsigned dim,
                                  unsigned *at,unsigned *size){
    if(!tmxWindowDim(dim)||lo>hi||hi>=dim)return false;
    for(unsigned n=8;n<=dim;n*=2){
      unsigned stride=n>32?n/4:8;
      unsigned a=lo&~(stride-1);
      if(a>dim-n)a=dim-n;
      if(hi-a<n){*at=a;*size=n;return true;}
    }
    return false;
}
static inline bool tmxWindowFit(unsigned x0,unsigned x1,unsigned y0,unsigned y1,
    unsigned sw,unsigned sh,TxWindow*out)
{
    return out&&tmxWindowRange(x0,x1,sw,&out->x,&out->w)&&
        tmxWindowRange(y0,y1,sh,&out->y,&out->h);
}
static inline int tmxWindowIndex(double u,unsigned n){
    if(u<0.)return 0;
    if(u>=n)return (int)n-1;
    return (int)u;
}
/* Constrain the *fitted* original endpoints, not uncorrected CPU UVs.
   Baseline and subwindow sample at the same covered pixel centers, including
   reversed UV and original clamp edges. A conservative 1/64-texel distance
   from internal sample boundaries is required on both bindings. final
   native interpolation and precision still need same-frame verification. */
static inline bool tmxWindowAxis(unsigned n,unsigned dim,unsigned origin,unsigned span,
    float a,float b,float* na,float* nb)
{
    if(!n||n>400||!tmxWindowDim(dim)||!tmxWindowDim(span)||span>dim||
       (origin&7)||origin>dim-span||!na||!nb||
       !isfinite(a)||!isfinite(b)||fabsf(a)>=64||fabsf(b)>=64)return false;
    double f=(double)a*dim-origin,l=(double)b*dim-origin;
    float aa=(float)(f/span),bb=(float)(l/span);
    if((double)aa*span!=f||(double)bb*span!=l||fabsf(aa)>=64||fabsf(bb)>=64)return false;
    for(unsigned i=0;i<n;i++){
      const double t=((double)i+0.5)/(double)n;
      const double old=(a+((double)b-a)*t)*dim,neu=(aa+((double)bb-aa)*t)*span;
      const int x=tmxWindowIndex(old,dim),p=tmxWindowIndex(neu,span);
      if(x!=p+(int)origin)return false;
      if((x&&old-x<1./64.)||(x+1<(int)dim&&x+1.-old<1./64.)||
         (p&&neu-p<1./64.)||(p+1<(int)span&&p+1.-neu<1./64.))return false;
    }
    *na=aa;*nb=bb;return true;
}
/* Caller points at an unchanged, validated L8/SCX1 source. No atlas data
   mutation, resampling, palette changes or future in-flight ownership. */
static inline bool tmxWindowUpload(uint8_t*d,const uint8_t*s,const TmTd*t,
    unsigned sw,unsigned sh,const TxWindow*q,void(*service)(void))
{
   if(!d||!s||!q||!tmxWindowDim(sw)||!tmxWindowDim(sh)||!tmxWindowDim(q->w)||
      !tmxWindowDim(q->h)||q->w>sw||q->h>sh||q->x>sw-q->w||q->y>sh-q->h||
      (q->x&7)||(q->y&7)||(t&&t->raw!=sw*sh))return false;
   unsigned xx[128];uint8_t tile[64];
   for(unsigned x=0;x<q->w;x+=8)xx[x/8]=tx_tile_axis(x,q->w,q->h,false);
   for(unsigned y=0;y<q->h;y+=8){
     unsigned yy=tx_tile_axis(y,q->w,q->h,true);
     const unsigned row=(q->y+y)*sw+q->x*8;
     for(unsigned x=0;x<q->w;x+=8){
       const unsigned off=row+x*8u; const uint8_t*p;
       if(!t)p=s+off;
       else if(t->shift>=6)p=td_block(t,off)+(off&t->mask);
       else{
         const unsigned b=t->mask+1;
         for(unsigned i=0;i<64;i+=b)memcpy(tile+i,td_block(t,off+i),b);
         p=tile;
       }
       memcpy(d+(yy|xx[x/8]),p,64);
     }
     if(service&&!(y&31u))service();
   }
   return true;
}
#endif
