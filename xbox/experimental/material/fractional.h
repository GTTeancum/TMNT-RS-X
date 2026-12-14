/* Exact fractional-alpha eligibility, private platform-only experiment. */
#ifndef TMNX_FRACTIONAL_H
#define TMNX_FRACTIONAL_H
#include <stdint.h>
#include <stdbool.h>
typedef struct { unsigned x0,x1,y0,y1; } WCrop;
typedef struct { uint32_t mid[8]; } WFrac;
static inline bool wfAny(const WFrac *m) {
  uint32_t v=0;for(unsigned i=0;i<8;i++)v|=m->mid[i];return v!=0;
}
static inline bool wfHas(const WFrac*m,unsigned i){return ((m->mid[i>>5]>>(i&31))&1u)!=0;}
static inline void wfPut(WFrac*m,unsigned i){m->mid[i>>5]|=1u<<(i&31);}
static inline WFrac wfFilter(const uint32_t *shaded,const WFrac *mid,unsigned af,unsigned ref){
  WFrac kept={0};
  for(unsigned j=0;j<8;j++)for(uint32_t a=mid->mid[j];a;a&=a-1){
    const unsigned i=j*32u+(unsigned)__builtin_ctz(a),v=shaded[i]>>24;
    /* alpha 0/255 is deliberately NOT classified here, even for ONE. */
    if(!af||(af==1u?v>=ref:v>ref))wfPut(&kept,i);
  }
  return kept;
}
static inline bool wfContainsValue(const WFrac *m,const uint32_t *colors,uint32_t value){
  for(unsigned j=0;j<8;j++)for(uint32_t a=m->mid[j];a;a&=a-1){
    unsigned i=j*32u+(unsigned)__builtin_ctz(a);
    if(colors[i]==value)return true;
  }
  return false;
}
static inline WCrop wfBounds(const unsigned*x,unsigned n,const unsigned*y,unsigned m,unsigned w,unsigned h){
  WCrop q={x[0],x[0],y[0],y[0]};
  for(unsigned i=1;i<n;i++){if(x[i]<q.x0)q.x0=x[i];if(x[i]>q.x1)q.x1=x[i];}
  for(unsigned j=1;j<m;j++){if(y[j]<q.y0)q.y0=y[j];if(y[j]>q.y1)q.y1=y[j];}
  /* Expand conservatively for nearest-coordinate path residuals. The
     actual hardware proof must still match color and canonical depth. */
  if(q.x0)q.x0--;
  if(q.y0)q.y0--;
  if(q.x1+1<w)q.x1++;
  if(q.y1+1<h)q.y1++;
  return q;
}
#endif
