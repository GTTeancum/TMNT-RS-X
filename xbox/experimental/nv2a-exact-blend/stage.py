#!/usr/bin/env python3
"""Stage only a new private source; do not build assets/media or modify donors."""
import argparse
import hashlib
from pathlib import Path
import shutil

PINS={
    "cd114cf8a64494be0cfd079abf45e156c1f0246cb0254c3b7004e66c6a6cc5b2",
    "4cdebbd1b132ae8524cebc15dc3c58b973e5a8a9e4957002c047dd43b54c0c7a",
    "651a278431076099766325e7f037d37829db67b98bebe3a7f67cf8b065fdf5db",
}
P=argparse.ArgumentParser()
P.add_argument("whole",type=Path)
P.add_argument("out",type=Path)
a=P.parse_args()
raw=a.whole.read_bytes()
if hashlib.sha256(raw).hexdigest() not in PINS:
    raise SystemExit("unreviewed donor")
s=raw.decode("ascii")
def edit(old,new):
    global s
    if s.count(old)!=1:
        raise SystemExit("changed or duplicate anchor: "+repr(old))
    s=s.replace(old,new,1)
edit('#include "driver.h"', '''#include "driver.h"
#ifdef TMNX_GPU_CERTIFIED_BLEND
#include "measured-profile.h"
/* Separate, immutable and positively admitted profile for this exact native
   backend; there is deliberately NO implementation accepting synthetic data.
   A source-only eligible arm may link its own always-NULL negative provider. */
extern const TmnBlendMap *tmnxQualifiedBlendMap(void *, enum TmnBlendMode, uint8_t);
#endif''')
edit('static unsigned wn, wp;', '''static unsigned wn, wp;
#ifdef TMNX_GPU_CERTIFIED_BLEND
/* No modification of an already queued palette; leases last until fence. */
static unsigned wemitCertified(const uint32_t *values){
  for(unsigned k=0;k<wp;k++)if(memcmp(wpal[k],values,sizeof(wpal[k]))==0)return k;
  if(wp>=NVL_PALETTES)return TMNX_PAL_NONE;
  memcpy(wpal[wp],values,sizeof(wpal[wp]));
  return wp++;
}
#endif''')
edit('    if(col&&a&&a!=255)return 8;', '''    uint32_t color=wargb(d->color);
    if(col&&a&&a!=255){
#ifdef TMNX_GPU_CERTIFIED_BLEND
       const enum TmnBlendMode m=pre?TMN_BLEND_PREMULT:TMN_BLEND_STRAIGHT;
       if(!tmnMapWord(tmnxQualifiedBlendMap(NULL,m,(uint8_t)a),m,color,&color))return 8;
#else
       return 8;
#endif
    }''')
edit('    unsigned p=0;const uint32_t color=wargb(d->color);','    unsigned p=0;')
edit('  if(wfAny(&survives)){\n    if(!wfracCrop(g,t,sampled,&survives))return 8;\n  }', '''#ifdef TMNX_GPU_CERTIFIED_BLEND
  bool nativeBlend=false;
  uint32_t certified[256];
#endif
  if(wfAny(&survives)&&!wfracCrop(g,t,sampled,&survives)){
#ifdef TMNX_GPU_CERTIFIED_BLEND
    const enum TmnBlendMode m=pre?TMN_BLEND_PREMULT:TMN_BLEND_STRAIGHT;
    /* Surviving set is conservative for the entire sheet, not a guessed
       crop class. Existing UV, ordering, clipping and alpha remain exact. */
    if(!tmnMapPalette(tmnxQualifiedBlendMap,NULL,m,wmat[ms].output,
                      survives.mid,certified))return 8;
    nativeBlend=true;
#else
    return 8;
#endif
  }''')
edit('    vp=tmxPalEmit(wslot+ms,wpal,&wp,NVL_PALETTES,wmat[ms].output);', '''#ifdef TMNX_GPU_CERTIFIED_BLEND
    if(nativeBlend)vp=wemitCertified(certified);else
#endif
    vp=tmxPalEmit(wslot+ms,wpal,&wp,NVL_PALETTES,wmat[ms].output);''')
edit('    if(why&&spatial&&wn&&wtryExactPatch(rem,wgpu.nc,&pending))why=0;', '''#ifdef TMNX_GPU_CERTIFIED_BLEND
    /* This arm only renders complete admitted frames on GPU. Otherwise the
       original cached renderer gets the full command list before GPU submit. */
    const bool useResidual=false;
#else
    const bool useResidual=true;
#endif
    if(useResidual&&why&&spatial&&wn&&wtryExactPatch(rem,wgpu.nc,&pending))why=0;''')
a.out.mkdir(mode=0o700)
(a.out/"whole.inl").write_text(s,encoding="ascii")
for f in ("blend-proof.h","probe-ramp.h","measured-profile.h"):
    shutil.copyfile(Path(__file__).with_name(f),a.out/f)
