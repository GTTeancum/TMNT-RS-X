/* Read exact original L8 Morton row bands from the packed backing, not whole
   1-MiB sheets. Two live 8px bands suffice for the original bilinear sampler.
   No floating-point, alpha or draw-state changes. Separate timing from display. */
#pragma once
#include <string.h>
typedef struct {const TmTd *m;unsigned base,width;uint8_t dense[8192];} TdRowCache;
#ifdef TMNX_TD_ROWS
static TdRowCache td_rows[2];static unsigned td_replace,td_row_fills,td_row_reused;static uint64_t td_copied;
#endif
static inline const uint8_t*td_l8_row(const C3D_Tex*t,bool transpose,unsigned row){
 if(!td_current)return (const uint8_t*)t->data+row;
#ifdef TMNX_TD_ROWS
 if(!transpose){
  const TmTd *m=td_current;const unsigned size=(unsigned)t->width*8u, base=row&~(size-1u);
  for(unsigned j=0;j<2;j++)if(td_rows[j].m==m&&td_rows[j].base==base&&td_rows[j].width==size){td_row_reused++;return td_rows[j].dense+(row-base);}
  TdRowCache *c=td_rows+(td_replace++&1u);c->m=m;c->base=base;c->width=size;td_row_fills++;td_copied+=size;
  for(unsigned off=0;off<size;){unsigned at=base+off,in=at&m->mask,n=(m->mask+1u)-in;if(n>size-off)n=size-off;memcpy(c->dense+off,td_block(m,at)+in,n);off+=n;}
  return c->dense+(row-base);
 }
#else
 (void)transpose;
#endif
 return NULL;
}
static inline unsigned td_i8(const uint8_t*p,unsigned row,unsigned x){return p?p[x]:td_byte(td_current,row+x);}
