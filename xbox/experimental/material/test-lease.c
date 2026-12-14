/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>
#include "pal-lease.h"
enum { LIMIT=160,MAX=224 };
static uint32_t frame[LIMIT][256],old[MAX][256];
static uint32_t memo[256][256],klabel[256];
static uint16_t lease[256];
static bool valid[256];
static unsigned queuedSlots[MAX],recorded,used,collisions;
static uint32_t palettePixel(unsigned material,unsigned index){
  return index*0x425223u ^ material*0xaaa12345u ^ (material<<24);
}
static unsigned choose(uint32_t key,unsigned real,bool tested){
 const unsigned set=tmxPalSet(key);unsigned i=set;
 for(;i<=set+1u;i++)if(valid[i]&&klabel[i]==real)break;
 if(i>set+1u){
  const bool v[]={valid[set],valid[set+1]};
  i=tmxPalVictim(set,key,v,lease);
  collisions+=lease[i]!=0;
  lease[i]=0;valid[i]=true;klabel[i]=real;
  for(unsigned j=0;j<256;j++)memo[i][j]=palettePixel(real,j);
 }
 if(!tested)return TMNX_PAL_NONE; /* Exact alpha/depth/geometry admission before DMA lease. */
 unsigned slot=tmxPalEmit(lease+i,frame,&used,LIMIT,memo[i]);
 if(slot!=TMNX_PAL_NONE){
  assert(recorded<MAX);
  queuedSlots[recorded]=slot;
  for(unsigned j=0;j<256;j++)old[recorded][j]=palettePixel(real,j);
  ++recorded;
 }
 return slot;
}
static void verify(void){
 for(unsigned i=0;i<recorded;i++)assert(!memcmp(old[i],frame[queuedSlots[i]],sizeof(frame[0])));
}
static void fresh(void){memset(lease,0,sizeof(lease));recorded=used=collisions=0;}
int main(void){
 for(unsigned n=72;n<=128;n+=56){
  fresh();
  for(unsigned i=0;i<n;i++)assert(choose((i<<8)|10u,i,true)!=TMNX_PAL_NONE);
  assert(collisions>=n-2&&used==n);verify();
 }
 fresh();
 for(unsigned i=0;i<224;i++){
  const bool actual=i%4==0;
  unsigned no=choose((i<<8)|10u,50+i,actual);
  assert((no!=TMNX_PAL_NONE)==actual);
 }
 assert(used==56);verify();
 fresh();
 // Same exact material reuses a lease when resident; cap is a real
 // immutable entry limit, not a hash-dependent early decline.
 assert(choose(20,15,true)==0);
 assert(choose(20,15,true)==0&&used==1);
 for(unsigned i=1;i<LIMIT;i++)assert(choose((i<<8)|20u,1000u+i,true)==i);
 assert(choose(20,4012u,true)==TMNX_PAL_NONE);
 assert(used==LIMIT);verify();
 fresh();assert(choose(20,4012u,true)==0);verify();
 puts("PASS 72/128 forced same-set collisions without false queue failures; immutable prior leases, true 160 cap, post-filter accounting and next-frame retirement.");
}
