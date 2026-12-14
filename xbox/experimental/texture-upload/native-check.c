/* SPDX-License-Identifier: GPL-3.0-or-later
 * Independent, original scalar addressing versus burst promotion, compiled on
 * host; caller owns bounded source and buffers. Entry not part of the game.
 */
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <time.h>
#define TMNX_TD_VALIDATOR_ONLY 1
#include "sample.h"
#include "tile-upload.h"
static uint32_t scalarX(unsigned x){static const uint8_t a[]={0,1,4,5,16,17,20,21};return ((x&~7u)<<3)+a[x&7];}
static uint32_t scalarY(unsigned y,unsigned w){static const uint8_t a[]={0,2,8,10,32,34,40,42};return (y&~7u)*w+a[y&7];}
static unsigned axis(unsigned v,unsigned width,unsigned height,bool y){
 unsigned bit=1,out=0;for(unsigned k=1;k<width||k<height;k<<=1){if(k<width){if(!y&&(v&k))out|=bit;bit<<=1;}if(k<height){if(y&&(v&k))out|=bit;bit<<=1;}}return out;
}
static int calls;static void svc(void){++calls;}
static double secs(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (double)t.tv_sec+t.tv_nsec*1e-9;}
static void orig(uint8_t*d,const uint8_t*s,const TmTd*t,unsigned w,unsigned h,bool n,uint32_t*m){
 unsigned xs[1024],ys[1024],so[1024];
 for(unsigned x=0;x<w;x++){xs[x]=axis(x,w,h,false);so[x]=scalarX(x);}
 for(unsigned y=0;y<h;y++)ys[y]=axis(y,w,h,true);
 for(unsigned y=0;y<h;y++){
  unsigned r=scalarY(y,w);for(unsigned x=0;x<w;x++){unsigned at=r+so[x],q=(t?td_byte(t,n?at>>1:at):s[n?at>>1:at]);if(n)q=(q>>((at&1)*4))&15;d[xs[x]|ys[y]]=q;m[q>>5]|=1u<<(q&31);}
  if(!(y&31u))svc();
 }
}
int check(const uint8_t*s,size_t n,unsigned w,unsigned h,int mode,double*old,double*new){
 if(!s||!old||!new||w<8||h<8||w>1024||h>1024||(w&(w-1u))||(h&(h-1u)))return 1;
 unsigned z=w*h;TmTd td;const TmTd*t=NULL;
 if(mode==2){if(!td_open(&td,s,n,z))return 2;t=&td;}else if((mode!=0&&mode!=1)||n!=(mode?z/2:z))return 3;
 uint8_t*a=malloc(z+32),*b=malloc(z+32);if(!a||!b)return 4;memset(a,0x7d,z+32);memset(b,0xe1,z+32);
 uint32_t aa[8]={0},bb[8]={0};calls=0;double t0=secs();orig(a+16,s,t,w,h,mode==1,aa);*old=secs()-t0;
 int c=calls;calls=0;t0=secs();bool ok=tx_upload(b+16,s,t,w,h,mode==1,bb,svc);*new=secs()-t0;
 int bad=!ok||calls!=c||!!memcmp(a+16,b+16,z)||!!memcmp(aa,bb,sizeof aa);
 for(int i=0;i<16;i++)bad|=a[i]!=0x7d||b[i]!=0xe1||a[z+16+i]!=0x7d||b[z+16+i]!=0xe1;
 free(a);free(b);return bad?5:0;
}
