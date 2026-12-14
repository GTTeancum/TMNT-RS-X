/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "patch-plan.h"
static uint32_t z[400u*240], rgba[400u*240], back[400u*240], owned[400u*240], packed[TMNX_PATCH_MAX_BYTES/4u];
static unsigned check(TmnPatchRect q){
 TmnPatchPlan p;
 assert(tmxPlanPatch(&p,q,z,96));
 assert(tmxPackPatchColor(packed,sizeof packed,rgba,&p));
 memset(back,0xa5,sizeof back);memset(owned,0,sizeof owned);
 for(unsigned i=0;i<p.nd;i++){
  TmnPatchDepth *d=&p.depth[i];
  assert(q.l<=d->box.l&&d->box.r<=q.r&&q.t<=d->box.t&&d->box.b<=q.b);
  for(unsigned y=d->box.t;y<d->box.b;y++)for(unsigned x=d->box.l;x<d->box.r;x++){
   unsigned at=y*400u+x;assert(!owned[at]++);back[at]=d->z;
  }
 }
 for(unsigned y=0;y<240;y++)for(unsigned x=0;x<400;x++){
  unsigned at=y*400u+x;
  bool inside=x>=q.l&&x<q.r&&y>=q.t&&y<q.b;
  assert(back[at]==(inside?z[at]:0xa5a5a5a5u));
  assert(owned[at]==(unsigned)inside);
  if(inside){
   unsigned i=(y-q.t)*p.pitch/4u+x-q.l;
   // Involution also catches accidentally dropping alpha in transport.
   assert(tmxPatchRgba(packed[i])==rgba[at]);
  }
 }
 return p.nd;
}
int main(void){
 TmnPatchPlan p;TmnPatchRect l={21,9,289,95},e={390,234,400,240};
 for(unsigned i=0;i<400u*240;i++)rgba[i]=(i*0x01234567u)^(i<<28);
 assert(check(l)==1);assert(check(e)==1);
 for(unsigned y=10;y<95;y++)for(unsigned x=115;x<199;x++)z[y*400+x]=0xffffffu;
 assert(check(l)==4);
 for(unsigned y=22;y<74;y++)for(unsigned x=32;x<57;x++)z[y*400+x]=0x800000u;
 assert(check(l)>4);
 z[239*400+399]=0x1000000u;assert(!tmxPlanPatch(&p,e,z,96)&&!p.nd&&!p.bytes);
 z[239*400+399]=0;
 assert(!tmxPlanPatch(&p,l,z,1)&&!p.nd&&!p.bytes);
 assert(!tmxPlanPatch(&p,(TmnPatchRect){0,0,400,240},z,96));
 const TmnPatchRect noisy={11,12,121,45};
 for(unsigned y=noisy.t;y<noisy.b;y++)for(unsigned x=noisy.l;x<noisy.r;x++)z[y*400+x]=x^y;
 assert(!tmxPlanPatch(&p,noisy,z,96)&&!p.nd&&!p.bytes);
 assert(!tmxPackPatchColor(packed,sizeof packed,rgba,&p));
 puts("PASS four crop fixtures: untouched exterior, canonical D24 exact once, ARGB alpha+channel exact; rejects density, overflow, and bad D24");
}
