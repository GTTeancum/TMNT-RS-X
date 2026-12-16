#!/usr/bin/env python3
"""Private host shadow on a disposable copy of a qualified standalone donor."""
from pathlib import Path
import argparse,shutil,subprocess

p=argparse.ArgumentParser();p.add_argument("donor",type=Path);p.add_argument("out",type=Path);p.add_argument("--geometry-wip",type=Path);a=p.parse_args()
src=a.donor.resolve(strict=True);out=a.out.parent.resolve(strict=True)/a.out.name
if out.exists() or out.is_relative_to(src):p.error("fresh detached output required")
out.mkdir(mode=0o700)
for d in ('runner','packed'):shutil.copytree(src/d,out/d)
for f in ('data.h','pal.h','lz11.c','lz11.h'):shutil.copyfile(src/f,out/f)
for f in ('shadow-pre.inl','shadow-post.inl'):shutil.copyfile(Path(__file__).with_name(f),out/'runner'/f)
r=out/'runner';q=out/'packed'/'render'
def edit(path,old,new,n=1):
    s=path.read_text()
    if s.count(old)!=n:raise ValueError(f"wrong donor {path.name} count={s.count(old)} {old}")
    path.write_text(s.replace(old,new))
edit(r/'render.c','static uint32_t blendAdvanced','#include "shadow-pre.inl"\nstatic uint32_t blendAdvanced')
edit(r/'render.c','blendNormal(d->color,color[off])','shadowBlend(d->color,color+off)')
edit(r/'render.c','blendNormal(src,color[off])','shadowBlend(src,color+off)',2)
edit(r/'ttm-scanline.inl','blendNormal(src,color[off])','shadowBlend(src,color+off)',2)
edit(r/'ttm-scanline.inl','blendNormal(src,color[off+x])','shadowBlend(src,color+off+x)')
# The full-width SIMD fill has its own normal blend math. Use the identical
# generic straight branch only for fractional fills while shadow mode is on.
edit(r/'ttm-scanline.inl','    const int n=xr-xl;\n    if(n*(yb-yt)<192||!writeC)return false;',
 '''    const int n=xr-xl;
    if(shadowActive&&(rgba>>24)>0&&(rgba>>24)<255)return false;
    if(n*(yb-yt)<192||!writeC)return false;''')
edit(q/'lane-kernels.inl','blendNormal(row->color,cp[x])','shadowBlend(row->color,cp+x)')
edit(r/'tcr2-replay.inl','#include "tape.inl"','#include "tape.inl"\n#include "shadow-post.inl"')
edit(r/'tcr2-replay.inl','    if(argc>1&&!strcmp(argv[1],"--measure"))','    if(argc>1&&!strcmp(argv[1],"--split-shadow"))return shadowMain(argc,argv);\n    if(argc>1&&!strcmp(argv[1],"--measure"))')
if a.geometry_wip:
    # Read only the geometry helpers from the exact published commit.
    def origin(path):
        return subprocess.check_output(["git","-C",a.geometry_wip,"show",
            f"612ff9c213f0e14e4bd9d30999bc412417042059:xbox/experimental/{path}"],text=True)
    root="renderer/code/render/"
    w=origin(root+"whole.inl")
    def section(text,a,b):return text[text.index(a):text.index(b,text.index(a))]
    contents=origin("material/fractional.h")+"\n"+origin(root+"pressure-window.h")+"\n"
    contents+=origin(root+"window.h").split("/* Caller points",1)[0]+"\n#endif\n"
    contents+=section(w,"typedef struct {\n  /* Packed scalar","typedef struct { unsigned texture;")
    contents+="typedef struct {float u0,u1,v0,v1;} Nv2Draw;\n"
    contents+=section(w,"static bool wfit(","static unsigned wcmp(")
    contents+=section(w,"static bool wcoords(","static bool wfracCrop(")
    (r/"crop-authority.inl").write_text(contents)
    for f in ("crop.inl","emit.inl","replay-wire.h"):shutil.copyfile(Path(__file__).with_name(f),r/f)
    edit(r/'tcr2-replay.inl','#include "shadow-post.inl"','#include "shadow-post.inl"\n#include "crop.inl"\n#include "emit.inl"')
    edit(r/'tcr2-replay.inl','    if(argc>1&&!strcmp(argv[1],"--split-shadow"))',
         '    if(argc>1&&!strcmp(argv[1],"--emit-private"))return emitMain(argc,argv);\n    if(argc>1&&!strcmp(argv[1],"--crop-only"))return cropMain(argc,argv);\n    if(argc>1&&!strcmp(argv[1],"--split-shadow"))')
subprocess.run(["cc","-std=gnu11","-O2","-fno-fast-math","-fno-strict-aliasing","-DTMNX_TCR2_CAPTURE","-DTMNX_TILE_HOST_ONLY",
 "-DTMNX_RASTER_LANES","-DTMNX_DEPTH_LANES","-DTMNX_TD_TARGET","-DTMNX_A8_DEPTH_EXPERIMENT","-DTMNX_SHADER_TABLE","-DTMNX_PACKED_NEAREST_SPANS",
 "-I"+str(q),"-I"+str(out/"packed"/"include"),"-I"+str(out),
 r/"render.c",q/"textures.c",out/"lz11.c","-lm","-lz","-o",out/"shadow"],check=True)
