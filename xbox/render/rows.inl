/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_PRESENT_ROWS_INL
#define TMNX_PRESENT_ROWS_INL
#include <stdint.h>
/* A full 8:5 run using CENTERED nearest source samples, not screen- or game-
   specific. Geometry and letter/pillar boxes still belong to the owner. The
   temporary line is ordinary memory. Never read from the CRTC target. */
static inline uint32_t tmnxP8Xrgb(uint32_t c){
#if defined(__GNUC__)||defined(__clang__)
 return (__builtin_bswap32(c)>>8)|UINT32_C(0xff000000);
#else
 return (c&0xff00u)|((c&0xffu)<<16)|((c>>16)&255u)|UINT32_C(0xff000000);
#endif
}
static inline void tmnxP8Row(uint32_t*out,const uint32_t*in,unsigned groups){
 for(unsigned k=0;k<groups;k++,out+=8,in+=5){
  uint32_t p0=tmnxP8Xrgb(in[0]),p1=tmnxP8Xrgb(in[1]),p2=tmnxP8Xrgb(in[2]);
  uint32_t p3=tmnxP8Xrgb(in[3]),p4=tmnxP8Xrgb(in[4]);
  out[0]=out[1]=p0;out[2]=p1;out[3]=out[4]=p2;out[5]=p3;out[6]=out[7]=p4;
 }
}

#ifdef TMNX_FIXED_SCANOUT_ROWS
/* Center sampling at 3:2 is floor((2*x + 1)/3): each even
 * source index occurs once, each odd index occurs twice. A span
 * can start at an odd index (a 25-source-pixel dirty group). */
static inline void tmnxP3RowSpan(uint32_t*out,const uint32_t*in,
                                 unsigned start,unsigned count){
 if((start&1u)&&count){
  uint32_t c=tmnxP8Xrgb(*in++);out[0]=out[1]=c;out+=2;--count;
 }
 while(count>=2){
  out[0]=tmnxP8Xrgb(in[0]);
  uint32_t c=tmnxP8Xrgb(in[1]);out[1]=out[2]=c;
  out+=3;in+=2;count-=2;
 }
 if(count)out[0]=tmnxP8Xrgb(in[0]);
}
#endif
#endif
