/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Original RGBA/D24 preservation for spatially disjoint CPU/GPU rendering.
 * No actor, asset, room, material name or other game-specific keys. */
#ifndef TMNX_PATCH_PLAN_H
#define TMNX_PATCH_PLAN_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
enum { TMNX_PATCH_W=400,TMNX_PATCH_H=240,TMNX_PATCH_MAX_PIXELS=24000,
       TMNX_PATCH_MAX_BYTES=112*1024,TMNX_PATCH_MAX_DEPTH=96 };
typedef struct {uint16_t l,t,r,b;} TmnPatchRect; /* half-open original logical coordinates */
typedef struct {TmnPatchRect box;uint32_t z;} TmnPatchDepth;
typedef struct {TmnPatchRect box;unsigned pitch,bytes,nd;
                TmnPatchDepth depth[TMNX_PATCH_MAX_DEPTH];} TmnPatchPlan;
static inline bool tmxPatchBox(TmnPatchRect a){
 return a.l<a.r&&a.t<a.b&&a.r<=TMNX_PATCH_W&&a.b<=TMNX_PATCH_H;
}
static inline uint32_t tmxPatchRgba(uint32_t rgba){
 return (rgba&0xff00ff00u)|((rgba>>16)&255u)|((rgba&255u)<<16);
}
static inline unsigned tmxPatchPitch(TmnPatchRect a){return (4u*(a.r-a.l)+63u)&~63u;}
/* Canonical source must be ordinary independent CPU logical D24 (low 24).
 * Greedy coalescing across rows only of identical positions/depth. A run
 * cannot claim an unverified adjacent texel or leave a gap. */
static inline bool tmxPlanPatch(TmnPatchPlan *out,TmnPatchRect box,
                             const uint32_t *depth,unsigned extra_commands){
 if(!out)return false;
 out->nd=out->bytes=0;
 if(!depth||!tmxPatchBox(box))return false;
 unsigned h=box.b-box.t,w=box.r-box.l,p=tmxPatchPitch(box),n=0;
 unsigned max=extra_commands<TMNX_PATCH_MAX_DEPTH?extra_commands:TMNX_PATCH_MAX_DEPTH;
 if(!max||w*h>TMNX_PATCH_MAX_PIXELS||p*h>TMNX_PATCH_MAX_BYTES)return false;
 for(unsigned y=box.t;y<box.b;y++){
  const uint32_t *row=depth+TMNX_PATCH_W*y;
  for(unsigned x=box.l;x<box.r;){
   const uint32_t z=row[x];if(z>0xffffffu)return false;
   unsigned right=x+1;while(right<box.r&&row[right]==z)++right;
   unsigned i=0;
   for(;i<n;i++){
    TmnPatchDepth *d=&out->depth[i];
    if(d->z==z&&d->box.b==y&&d->box.l==x&&d->box.r==right){
      ++d->box.b;break;
    }
   }
   if(i==n){
    if(n==max)return false;
    out->depth[n++]=(TmnPatchDepth){{(uint16_t)x,(uint16_t)y,(uint16_t)right,(uint16_t)(y+1u)},z};
   }
   x=right;
  }
 }
 out->box=box;out->pitch=p;out->bytes=p*h;out->nd=n;return true;
}
/* Destination is hidden, contiguous GPU texture staging, never front/target. */
static inline bool tmxPackPatchColor(uint32_t *dst,unsigned capacity,const uint32_t *source,const TmnPatchPlan *p){
 if(!p||!dst||!source||!tmxPatchBox(p->box)||!p->nd||p->pitch!=tmxPatchPitch(p->box)||
    p->bytes!=p->pitch*(unsigned)(p->box.b-p->box.t)||p->bytes>capacity)return false;
 for(unsigned y=p->box.t;y<p->box.b;y++){
  uint32_t *r=dst+((y-p->box.t)*p->pitch)/4u;
  const uint32_t *c=source+y*TMNX_PATCH_W+p->box.l;
  unsigned x=0;for(;x<(unsigned)(p->box.r-p->box.l);x++)r[x]=tmxPatchRgba(c[x]);
  for(;x<p->pitch/4u;x++)r[x]=0;
 }
 return true;
}
#endif
