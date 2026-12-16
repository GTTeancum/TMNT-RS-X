/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Offline output comparison only. Do not compile into the ordinary game. */
#ifndef TMNX_TILE_HOST_ONLY
#error detached host model only
#endif
static bool shadowActive;
static unsigned shadowPixels[400*240],shadowAlpha[256],shadowDraws;
static unsigned shadowOneRoundError[4];
static uint32_t *shadowBase;
static unsigned shadowDrawPixels;
static inline unsigned r255(unsigned n){return (n+127)/255;}
static inline uint32_t shadowBlend(uint32_t src,uint32_t *dst){
    unsigned a=src>>24;
    if(!shadowActive||!a||a==255)return blendNormal(src,*dst);
    ++shadowAlpha[a];++shadowDrawPixels;
    unsigned off=(unsigned)(dst-shadowBase);
    if(off<400u*240u)++shadowPixels[off];
    uint32_t q=0;
    for(unsigned j=0;j<4;j++){
        unsigned s=(src>>(j*8u))&255u,d=(*dst>>(j*8u))&255u;
        unsigned split=r255(s*a)+r255(d*(255-a));
        q|=split<<(j*8u);
        shadowOneRoundError[j]+=split!=r255(s*a+d*(255-a));
    }
    return q;
}
