/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../renderer/code/render/texture-backing.h"
#include <assert.h>
#include <stdio.h>
#define RAW(at,n) tmxTexDense((const void*)(uintptr_t)(at),(n))
#define PACK(id,idn,src,n) tmxTexPacked((const void*)(uintptr_t)(id),(idn),(const void*)(uintptr_t)(src),(n))
static unsigned rng=0x4620431;static unsigned next(void){rng=1664525u*rng+1013904223u;return rng;}
static bool slow(TmxTexSpan a,TmxTexSpan b){
  if(!a.at||!b.at)return false;
  for(size_t i=0;i<a.n;i++)for(size_t j=0;j<b.n;j++)if(a.at+i==b.at+j)return true;
  return false;
}
int main(void){
  TmxTexBacking a=PACK(1000,72,800000,8192),b=PACK(1200,72,1000000,16384),dense=RAW(3000,300);
  /* Numerically inside a 1024x1024 logical span after the handle, physically unrelated. */
  assert(!tmxTexTouches(a,b)&&!tmxTexTouches(a,dense)&&!tmxTexTouches(b,dense));
  assert(tmxTexTouches(a,RAW(1000,1))&&tmxTexTouches(a,RAW(1071,1))&&!tmxTexTouches(a,RAW(1072,1)));
  assert(tmxTexTouches(a,RAW(808191,1))&&!tmxTexTouches(a,RAW(808192,400)));
  assert(tmxTexTouches(a,RAW(799990,11))&&!tmxTexTouches(a,RAW(799990,10)));
  assert(tmxTexTouches(dense,RAW(3299,1))&&!tmxTexTouches(dense,RAW(3300,1)));
  assert(tmxTexTouches(a,a)&&tmxTexTouches(b,b)&&tmxTexTouches(dense,dense));
  assert(!tmxTexTouches(a,RAW(0,1))&&!tmxTexTouches(a,RAW(1000,0)));
  assert(tmxTexTouches(RAW(UINTPTR_MAX-15,16),RAW(UINTPTR_MAX,1)));
  assert(!tmxTexTouches(RAW(UINTPTR_MAX-15,16),RAW(1,1)));
  /* Two views of real overlapping backing must retire together, even if
     their descriptor addresses differ. */
  assert(tmxTexTouches(a,PACK(5000,72,808180,32)));
  for(unsigned i=0;i<200000;i++){
    TmxTexBacking x=PACK(next()%128,next()%12,next()%128,next()%12);
    TmxTexBacking y=PACK(next()%128,next()%12,next()%128,next()%12);
    const bool truth=slow(x.a,y.a)||slow(x.b,y.a)||slow(x.a,y.b)||slow(x.b,y.b);
    assert(tmxTexTouches(x,y)==truth&&tmxTexTouches(y,x)==truth);
  }
  puts("200000 dual-backing reference comparisons + dense, payload, descriptor, boundary and alias controls passed");
}
