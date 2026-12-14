/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Conservative disjoint dirty rectangle admission; CPU/GPU agree on tiles.
 * Opt-in host reference until actual scene coverage justifies native wiring. */
#ifndef TMNX_PATCH_TILES_H
#define TMNX_PATCH_TILES_H
#include "patch-plan.h"
enum{ TMNX_PATCH_TILE=8,TMNX_PATCH_TILE_X=50,TMNX_PATCH_TILE_Y=30,TMNX_PATCH_TILE_MAX=8 };
typedef struct {uint64_t row[TMNX_PATCH_TILE_Y];} TmnPatchTiles;
typedef struct {unsigned n,pixels,bytes;TmnPatchRect q[TMNX_PATCH_TILE_MAX];} TmnPatchTilePlan;
static inline bool tmxPatchMark(TmnPatchTiles *set,TmnPatchRect q){
 if(!set||!tmxPatchBox(q))return false;
 const unsigned x0=q.l/8u,x1=(q.r+7u)/8u,y0=q.t/8u,y1=(q.b+7u)/8u;
 const uint64_t mask=((UINT64_C(1)<<(x1-x0))-1u)<<x0;
 for(unsigned y=y0;y<y1;y++)set->row[y]|=mask;
 return true;
}
static inline bool tmxPatchTilePlan(const TmnPatchTiles *set,TmnPatchTilePlan *out){
 if(!out)return false;out->n=out->pixels=out->bytes=0;
 if(!set)return false;unsigned n=0;
 TmnPatchTilePlan p={0};
 for(unsigned y=0;y<TMNX_PATCH_TILE_Y;y++){
  uint64_t row=set->row[y];
  if(row>>TMNX_PATCH_TILE_X)return false;
  while(row){
   const unsigned x=(unsigned)__builtin_ctzll(row);unsigned last=x+1;
   while(last<TMNX_PATCH_TILE_X&&((row>>last)&1u))++last;
   row&=~(((UINT64_C(1)<<(last-x))-1u)<<x);
   TmnPatchRect q={x*8,y*8,last*8,(y+1)*8};unsigned k=0;
   for(;k<n;k++){
    TmnPatchRect *r=p.q+k;
    if(r->l==q.l&&r->r==q.r&&r->b==q.t){r->b=q.b;break;}
   }
   if(k==n){if(n==TMNX_PATCH_TILE_MAX)return false;p.q[n++]=q;}
  }
 }
 if(!n)return false;
 for(unsigned i=0;i<n;i++){
  TmnPatchRect q=p.q[i];
  const unsigned h=q.b-q.t,w=q.r-q.l;
  // Allow independent 64-byte address alignment between subpatches.
  p.pixels+=h*w;p.bytes+=tmxPatchPitch(q)*h;
  if(p.pixels>TMNX_PATCH_MAX_PIXELS||p.bytes>TMNX_PATCH_MAX_BYTES)return false;
 }
 p.n=n;*out=p;return true;
}
#endif
