/* GPL-3.0-or-later. Independent unpacked scalar oracle, no authored data. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define TMNX_TD_VALIDATOR_ONLY 1
#include "sample.h"
#include "packed-span.inl"
static uint32_t gen=0x295b77b1u;
static uint32_t next(void){gen^=gen<<13;gen^=gen>>17;gen^=gen<<5;return gen;}
static void wr32(uint8_t*p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(i*8));}
static unsigned spread(unsigned a){unsigned b=0;for(unsigned i=0;i<3;++i)b|=((a>>i)&1u)<<(2u*i);return b;}
static unsigned tx(unsigned x){return 64u*(x/8u)+spread(x%8u);}
static unsigned ty(unsigned y,unsigned w){return w*(y&~7u)+2u*spread(y%8u);}
static uint64_t checks;
static unsigned boundaries;
static void probe(unsigned w,unsigned h,unsigned sh,unsigned wb){
 const unsigned raw=w*h,len=1u<<sh,cnt=raw>>sh,dis=cnt<(wb==1?17u:273u)?cnt:(wb==1?17u:273u);
 if(raw%len||((w*8u)&(len-1u))||!cnt)return;
 const unsigned dt=36+cnt*wb,total=dt+dis*len;
 uint8_t*block=calloc(1,total),*dense=malloc(raw);assert(block&&dense);
 memcpy(block,"TD01",4);wr32(block+4,raw);wr32(block+8,cnt);block[12]=(uint8_t)sh;block[14]=(uint8_t)wb;
 wr32(block+16,dis);wr32(block+20,36);wr32(block+24,dt);wr32(block+28,total);
 for(unsigned i=dt;i<total;i++)block[i]=(uint8_t)next();
 for(unsigned i=0;i<cnt;i++){
  unsigned k=(i==cnt-1?dis-1:next()%dis);
  block[36+i*wb]=(uint8_t)k;if(wb==2)block[37+i*wb]=(uint8_t)(k>>8);
  memcpy(dense+i*len,block+dt+k*len,len);
 }
 TmTd m;assert(td_open(&m,block,total,raw));
 uint32_t *c0=malloc((1024+8)*sizeof *c0),*d0=malloc((1024+8)*sizeof *d0),*c1=malloc((1024+8)*sizeof *c1),*d1=malloc((1024+8)*sizeof *d1);
 assert(c0&&d0&&c1&&d1);
 for(unsigned test=0;test<20;test++){
  unsigned width=test%4==0?1024:test%4==1?32:test%4==2?399:32+next()%993u;
  unsigned off[1024],pal[256];uint32_t dep=next()&0xffffffu;
  const unsigned dir=test&1, clip=(test>>1)&1;
  const int offset=(int)(next()%w)-(int)(w/4);
  const unsigned advance=1+next()%51u;
  for(unsigned i=0;i<width;i++){
   unsigned e=dir?(width-1-i):i;
   int ix=offset+(int)((advance*e+((test*31)%32u))/32u);
   off[i]=tx(ix<0?0:ix>=(int)w?w-1u:(unsigned)ix);
  }
  for(unsigned j=0;j<256;j++)pal[j]=(next()&0xffffffu)|((test%6==0||((test%6!=3)&&(next()&1)))?0xff000000u:0);
  for(unsigned j=0;j<1024+8;j++){c1[j]=c0[j]=next();d1[j]=d0[j]=next()&0xffffffu;}
  TmnxPackedRun ranges[256];unsigned n=0;assert(tmnxPackedRuns(&m,w,off,width,ranges,&n)&&n>=1&&n<=256);
  unsigned y=test%5==0?h-1:test%5==1?0:next()%h,row=ty(y,w);
  for(unsigned x=0;x<width;x++){
   assert(row+off[x]<raw);
   uint32_t src=pal[dense[row+off[x]]];bool opaque=(src>>24)==255;
   if(!clip||opaque)d0[x+3]=dep;
   if(opaque)c0[x+3]=src;
  }
  if(clip)tmnxPackedDrawAlphaDepthClip(&m,pal,c1+3,d1+3,n,m.mask,off,ranges,row,dep);
  else tmnxPackedDrawZeroAlphaDepth(&m,pal,c1+3,d1+3,n,m.mask,off,ranges,row,dep);
  assert(!memcmp(c0,c1,(1024+8)*sizeof *c0)&&!memcmp(d0,d1,(1024+8)*sizeof *d0));
  checks+=width;
  off[0]=w*8u;assert(!tmnxPackedRuns(&m,w,off,width,ranges,&n));off[0]=0;
  assert(!tmnxPackedRuns(&m,w,off,31,ranges,&n));boundaries+=2;
 }
 free(c0);free(d0);free(c1);free(d1);free(dense);free(block);
}
int main(void){
 for(unsigned w=8;w<=1024;w*=2)for(unsigned h=8;h<=1024;h*=2)for(unsigned sh=3;sh<=9;sh++)for(unsigned b=1;b<=2;b++)probe(w,h,sh,b);
 assert(checks>7000000u&&boundaries>30000u);
 printf("Independent dense oracle: %llu exact color + depth pixels; %u refusal controls. No data or guest.\n",(unsigned long long)checks,boundaries);
}
