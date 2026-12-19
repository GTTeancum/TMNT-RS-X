/* Read-only authored sheet dictionary; no source texel or palette change.
   All bounds and indices are validated once before any unchecked inner-loop
   gather. A malformed private cache must fall back to the original asset. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
typedef struct TmTd { const uint8_t *keys,*blocks; unsigned shift,mask,bytes,cols,raw; } TmTd;
static uint32_t td_rd(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static bool td_open(TmTd *m,const uint8_t *p,size_t size,unsigned expected){
    if(!m||!p||size<36||p[0]!='T'||p[1]!='D'||p[2]!='0'||p[3]!='1')return false;
    unsigned raw=td_rd(p+4),cnt=td_rd(p+8),s=p[12]|(unsigned)p[13]<<8,w=p[14]|(unsigned)p[15]<<8;
    unsigned distinct=td_rd(p+16),t=td_rd(p+20),base=td_rd(p+24),end=td_rd(p+28);
    if(raw!=expected||!raw||raw>4194304||s<3||s>9||w<1||w>2||
       raw&((1u<<s)-1)||cnt!=(raw>>s)||!distinct||distinct>cnt||distinct>(w==1?256:65536)
       ||t!=36||base!=t+cnt*w||end!=base+(distinct<<s)||end!=size||td_rd(p+32))return false;
    for(unsigned j=0;j<cnt;j++){
        const uint8_t *q=p+t+j*w;
        if((q[0]+(w==2?((unsigned)q[1]<<8):0))>=distinct)return false;
    }
    *m=(TmTd){p+t,p+base,s,(1u<<s)-1,w,distinct,raw};return true;
}
static inline __attribute__((always_inline)) const uint8_t* td_block(const TmTd *m,unsigned offset){
    const uint8_t *p=m->keys+(offset>>m->shift)*m->bytes;
    unsigned id=p[0]+(m->bytes==2?(unsigned)p[1]<<8:0);
    return m->blocks+(id<<m->shift);
}
static inline __attribute__((always_inline)) uint8_t td_byte(const TmTd*m,unsigned where){return td_block(m,where)[where&m->mask];}
#ifndef TMNX_TD_VALIDATOR_ONLY
#ifdef TMNX_TD_TARGET
const TmTd *tmnxTdLookup(const void*);
static const TmTd *td_current;
static inline void td_use(const C3D_Tex*t){td_current=t?tmnxTdLookup(t->data):NULL;}
#else
static TmTd td_maps[64];static const void *td_idx[64];static unsigned td_count;
static const TmTd *td_current;
static inline void td_use(const C3D_Tex*t){td_current=NULL;if(t)for(unsigned z=0;z<td_count;z++)if(t->data==td_idx[z]){td_current=td_maps+z;break;}}
#endif
static inline uint32_t td_color(const void*data,GPU_TEXCOLOR fmt,unsigned pix,const uint32_t*pal) {
    if(!td_current)return textureColor(data,fmt,pix,pal);
    const TmTd *m=td_current;unsigned byte,p0=0;
    switch(fmt){
      case GPU_RGBA8:byte=pix<<2;break;
      case GPU_RGB8:{byte=pix*3;uint8_t b[3]={td_byte(m,byte),td_byte(m,byte+1),td_byte(m,byte+2)};return textureColor(b,fmt,0,pal);}
      case GPU_RGBA5551:case GPU_RGB565:case GPU_RGBA4:case GPU_LA8:case GPU_HILO8:byte=pix<<1;break;
      case GPU_L4:case GPU_A4:byte=pix>>1;p0=pix&1;break;
      default:byte=pix;break;
    }
    return textureColor(td_block(m,byte)+(byte&m->mask),fmt,p0,pal);
}
#endif
