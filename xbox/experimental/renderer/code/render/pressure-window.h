/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_PRESSURE_WINDOW_H
#define TMNX_PRESSURE_WINDOW_H
#include <stdint.h>
enum { TXW_MIN_SAVING=32u*1024u, TXW_MAX_PROBES=6u, TXW_NO_SLOT=0xffffffffu };
/* Plan only for a viable full-sheet group which would evict idle resident pages.
   The exact existing UV validator, allocator, visibility/fence ownership and
   physical memory floor still apply. No budget or content-dependent overrides. */
static inline uint32_t txwPressureTarget(uint32_t extraFree,uint32_t extraCap){
    return extraFree>extraCap?extraFree:extraCap;
}
static inline uint32_t txwSavings(uint32_t full,uint32_t cropped){
    if(!full||full>1024u*1024u||!cropped||cropped>full/2u ||
       ((full|cropped)&4095u) || full-cropped<TXW_MIN_SAVING)return 0;
    return full-cropped;
}
/* Select in descending savings order, deterministically. Rejecting a UV
   certificate removes exactly one candidate; it does not force a full fallback. */
static inline uint32_t txwPressureNext(uint32_t* savings,uint32_t n,uint32_t* saved){
    unsigned best=TXW_NO_SLOT,max=0;
    if(!saved)return TXW_NO_SLOT;
    *saved=0;
    if(!savings||!n||n>128)return TXW_NO_SLOT;
    for(unsigned i=0;i<n;i++)if(savings[i]>max){max=savings[i];best=i;}
    if(best!=TXW_NO_SLOT){savings[best]=0;*saved=max;}
    return best;
}
#endif
