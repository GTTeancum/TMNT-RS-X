/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdlib.h>
#include <time.h>
#define TMNX_TD_VALIDATOR_ONLY
#include "../../render/sample.h"
#include "tile-upload.h"
#include "../renderer/code/render/window.h"
/* Independent logical coordinate interleave (not tx_tile_axis). */
static unsigned morton(unsigned x,unsigned y,unsigned w,unsigned h){
 unsigned n=0,k=0;for(unsigned bit=1;bit<w||bit<h;bit*=2){
    if(bit<w)n|=(unsigned)!!(x&bit)<<k++;
    if(bit<h)n|=(unsigned)!!(y&bit)<<k++;
 }return n;
}
static uint8_t expected(const uint8_t*s,const TmTd*t,unsigned w,unsigned x,unsigned y){
 unsigned off=(y/8)*8*w+(x/8)*64+morton(x%8,y%8,8,8);
 return t?td_byte(t,off):s[off];
}
static unsigned page(unsigned w,unsigned h){return (w*h+4095)&~4095u;}
int plan(unsigned x,unsigned y,unsigned w,unsigned h,unsigned sw,unsigned sh,unsigned*out){
 TxWindow q;
 if(!tmxWindowFit(x,x+w-1,y,y+h-1,sw,sh,&q))return 0;
 out[0]=q.x;out[1]=q.y;out[2]=q.w;out[3]=q.h;return page(q.w,q.h);
}
static double sec(void){return (double)clock()/CLOCKS_PER_SEC;}
int witness(const uint8_t*s,size_t n,unsigned packed,unsigned sw,unsigned sh,const TxWindow *q,double *times){
 TmTd td={0};const TmTd*p=NULL;
 if(packed){if(!td_open(&td,s,n,sw*sh))return 1;p=&td;}
 else if(n!=sw*sh)return 2;
 uint8_t*d=malloc(q->w*q->h+32),*full=malloc(sw*sh);assert(d&&full);
 memset(d,0xb4,q->w*q->h+32);
 unsigned used[8];double t=sec();
 for(unsigned j=0;j<8;j++){memset(used,0,sizeof used);if(!tx_upload(full,s,p,sw,sh,false,used,NULL))return 3;}
 times[0]=sec()-t;t=sec();
 for(unsigned j=0;j<8;j++)if(!tmxWindowUpload(d+16,s,p,sw,sh,q,NULL))return 4;
 times[1]=sec()-t;int bad=0;
 for(unsigned y=0;y<q->h;y++)for(unsigned x=0;x<q->w;x++){
   uint8_t e=expected(s,p,sw,q->x+x,q->y+y);
   if(d[16+morton(x,y,q->w,q->h)]!=e||full[morton(q->x+x,q->y+y,sw,sh)]!=e)bad=5;
 }
 for(unsigned i=0;i<16;i++)assert(d[i]==0xb4&&d[q->w*q->h+16+i]==0xb4);
 free(d);free(full);return bad;
}
int uvtest(void){
 unsigned cases=0,good=0,wrong=0;float x,y;uint32_t seed=0x102978f1u;
 #define NEXT() (seed=seed*1664525u+1013904223u)
 for(unsigned i=0;i<45000;i++){
    unsigned sw=8u<<(NEXT()%8),sh=8u<<((NEXT()>>8)%8);
    unsigned a=(NEXT()>>8)%sw,b=(NEXT()>>8)%sh;
    unsigned c=a+1+(NEXT()>>8)%(sw-a),d=b+1+(NEXT()>>8)%(sh-b);
    unsigned which=NEXT()>>29;
    const unsigned dim=(which&1)?sw:sh,lo=(which&1)?a:b,hi=(which&1)?c:d;
    TxWindow win;assert(tmxWindowFit(a,c-1,b,d-1,sw,sh,&win));
    const unsigned org=(which&1)?win.x:win.y,span=(which&1)?win.w:win.h;
    unsigned n=(which&2)?hi-lo:1+(NEXT()>>8)%400;
    if(n>400)n=400;
    float f=(float)lo/dim,l=(float)hi/dim;
    if(which&4){float s=f;f=l;l=s;}
    if(i%11==0)f=nextafterf(f,INFINITY);
    bool pass=tmxWindowAxis(n,dim,org,span,f,l,&x,&y);
    ++cases;
    if(pass){
      ++good;
      for(unsigned j=0;j<n;j++){
         float t=((float)j+0.5f)/(float)n;
         int before=tmxWindowIndex((float)((f+(l-f)*t)*dim),dim);
         int after=tmxWindowIndex((float)((x+(y-x)*t)*span),span)+(int)org;
         if(before!=after)++wrong;
      }
    }
 }
 /* True fail-closed cases: wrong source coverage, internal seam, oversized / non-finite. */
 assert(!tmxWindowAxis(8,128,8,8,0.f,1.f,&x,&y));
 assert(!tmxWindowAxis(1,128,0,8,1.f/128,1.f/128,&x,&y));
 assert(!tmxWindowAxis(8,128,0,8,NAN,0.f,&x,&y));
 assert(!tmxWindowAxis(8,128,1,8,0.f,0.f,&x,&y));
 assert(tmxWindowAxis(7,128,0,8,-1.f/128,0.f,&x,&y)); /* original outside left edge */
 assert(tmxWindowAxis(7,128,120,8,1.f,1.f+1.f/128,&x,&y)); /* outside right edge */
 assert(!wrong&&good>1000&&good<cases);return (int)good;
}

int main(void){
 uint8_t src[32*32];for(unsigned i=0;i<sizeof src;i++)src[i]=(uint8_t)(i*73u+101u);
 const TxWindow window={8,8,16,16};double times[2];assert(witness(src,sizeof src,0,32,32,&window,times)==0);
 return uvtest()>0?0:1;
}
