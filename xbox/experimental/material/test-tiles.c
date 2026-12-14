/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <assert.h>
#include "patch-tiles.h"
static void count(const TmnPatchTiles *set,const TmnPatchTilePlan *p){
 unsigned n=0;
 for(unsigned y=0;y<240;y++)for(unsigned x=0;x<400;x++){
  unsigned j=0;
  for(unsigned i=0;i<p->n;i++){
   TmnPatchRect b=p->q[i];j+=x>=b.l&&x<b.r&&y>=b.t&&y<b.b;
  }
  assert(j==((set->row[y/8]>>(x/8))&1u));n+=j;
 }
 assert(n==p->pixels);
}
int main(void){
 TmnPatchTiles s={0}; TmnPatchTilePlan p;
 assert(tmxPatchMark(&s,(TmnPatchRect){0,10,39,60}));
 assert(tmxPatchMark(&s,(TmnPatchRect){299,200,399,239}));
 assert(tmxPatchTilePlan(&s,&p)&&p.n==2&&p.pixels<8000);
 count(&s,&p);
 assert(tmxPatchMark(&s,(TmnPatchRect){24,25,36,88}));
 assert(tmxPatchTilePlan(&s,&p)&&p.n==3);count(&s,&p);
 assert(tmxPatchMark(&s,(TmnPatchRect){0,0,400,240}));
 assert(!tmxPatchTilePlan(&s,&p)&&!p.n);
 s=(TmnPatchTiles){0};
 for(unsigned i=0;i<9;i++)assert(tmxPatchMark(&s,(TmnPatchRect){i*16,8,i*16+1,9}));
 assert(!tmxPatchTilePlan(&s,&p)&&!p.n); /* cap before changing an active GPU frame */
 puts("PASS 192,000 disjoint tile-union coverage checks, full-screen or overly fragmented dirty surfaces refused.");
}
