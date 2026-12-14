/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include "render.h"
static inline unsigned sat(int v) {return v < 0 ? 0u : v > 255 ? 255u : (unsigned)v;}
static inline unsigned mul8(unsigned a,unsigned b) {unsigned k=a*b+128; return (k+(k>>8))>>8;}
static inline unsigned expand5(unsigned x) {return (x<<3)|(x>>2);}
static inline unsigned expand6(unsigned x) {return (x<<2)|(x>>4);}
static inline unsigned expand4(unsigned x) {return x*17u;}
static inline unsigned ch(uint32_t c,int i) {return (c>>(i*8))&255;}
static inline uint32_t rgba(unsigned r,unsigned g,unsigned b,unsigned a) {return r|(g<<8)|(b<<16)|(a<<24);}
static inline unsigned rd16(const uint8_t*p) {return p[0]|((unsigned)p[1]<<8);}
static inline uint32_t rd32(const uint8_t*p) {return rd16(p)|(rd16(p+2)<<16);}
static inline unsigned tiledX(unsigned x) {
    static const uint8_t lo[8]={0,1,4,5,16,17,20,21};
    return ((x&~7u)<<3)+lo[x&7];
}
static inline unsigned tiledY(unsigned y,unsigned w) {
    static const uint8_t lo[8]={0,2,8,10,32,34,40,42};
    return ((y&~7u)*w)+lo[y&7];
}
static inline uint32_t textureColor(const uint8_t*d,GPU_TEXCOLOR format,unsigned at,const uint32_t*pal) {
    unsigned v;
    switch(format){
    case GPU_RGBA8: {const uint8_t*p=d+at*4; return rgba(p[3],p[2],p[1],p[0]);}
    case GPU_RGB8: {const uint8_t*p=d+at*3; return rgba(p[2],p[1],p[0],255);}
    case GPU_RGBA5551:
        v=rd16(d+at*2);return rgba(expand5(v>>11),expand5((v>>6)&31),expand5((v>>1)&31),(v&1)*255);
    case GPU_RGB565:
        v=rd16(d+at*2);return rgba(expand5(v>>11),expand6((v>>5)&63),expand5(v&31),255);
    case GPU_RGBA4:
        v=rd16(d+at*2);return rgba(expand4(v>>12),expand4((v>>8)&15),expand4((v>>4)&15),expand4(v&15));
    case GPU_LA8: v=d[2*at+1];return rgba(v,v,v,d[2*at]);
    case GPU_HILO8:return rgba(d[2*at+1],d[2*at],0,255);
    case GPU_L8: v=d[at];return pal?pal[v]:rgba(v,v,v,255);
    case GPU_A8:return rgba(0,0,0,d[at]);
    case GPU_LA4:v=d[at];return rgba(expand4(v>>4),expand4(v>>4),expand4(v>>4),expand4(v&15));
    case GPU_L4:v=(d[at>>1]>>((at&1)*4))&15;return pal?pal[v]:rgba(expand4(v),expand4(v),expand4(v),255);
    case GPU_A4:v=(d[at>>1]>>((at&1)*4))&15;return rgba(0,0,0,expand4(v));
    default:return 0;
    }
}
bool tmnxTextureDecompress(const uint8_t *, size_t, uint8_t *, size_t);
void tmnxDecodeETC(const C3D_Tex *, uint32_t *);
