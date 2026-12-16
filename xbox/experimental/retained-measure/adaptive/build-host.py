#!/usr/bin/env python3
"""Build isolated host-only retained tape comparison from exact reviewed donors."""
from pathlib import Path
from hashlib import sha256
from argparse import ArgumentParser
import re,shutil,subprocess,sys

HOME=Path(__file__).resolve().parent
PIN="612ff9c213f0e14e4bd9d30999bc412417042059"
LEGACY={"capture":"199d13f60641cf0759b2db80a9bd8929db91ff4c281df119c3c9ae2e00cd881c",
        "replay":"6eb8e0fceddf2b0356d4135034112c54671b2637f69473fbf119fa8e4e71fe91"}
p=ArgumentParser()
p.add_argument("wip",type=Path);p.add_argument("legacy_tools",type=Path);p.add_argument("out",type=Path)
a=p.parse_args();repo=a.wip.resolve(strict=True);legacy=a.legacy_tools.resolve(strict=True)
out=a.out.parent.resolve(strict=True)/a.out.name
if out.exists() or out.is_symlink() or out.is_relative_to(repo):p.error("fresh detached output required")
out.mkdir(mode=0o700)
def inspect(leaf):
    return subprocess.check_output(["git","-C",repo,"show",f"{PIN}:{leaf}"])
def tree(leaf,dst):
    entries=subprocess.check_output(["git","-C",repo,"ls-tree","-r",PIN,leaf],text=True)
    for item in entries.splitlines():
        meta,sep,path=item.partition("\t")
        assert sep and meta.startswith(("100644 blob ","100755 blob "))
        q=dst/Path(path).relative_to(leaf)
        q.parent.mkdir(exist_ok=True,parents=True)
        q.write_bytes(inspect(path))
def run(*argv,**kw):subprocess.run(argv,check=True,**kw)
tree("xbox",out/"donor/xbox")
for name in ("data.h","pal.h","lz11.c","lz11.h"):
    (out/name).write_bytes(inspect(f"source/{name}"))
# Most copied sources are never used, but all are explicitly hash-pinned text.
plat=out/"packed"
run(sys.executable,out/"donor/xbox/experimental/packed-span/stage-platform.py","--game-root",out/"donor","--output",plat,"--mode","enabled")
e=out/"donor/xbox/experimental/retained-tiles"
r=plat/"render"
def patch(path,x,y):
    b=path.read_text()
    if b.count(x)!=1:raise RuntimeError(f"unexpected source shape: {path.name}: {x}")
    path.write_text(b.replace(x,y,1))
run(sys.executable,e/"stage-capture.py",r/"render.c",legacy/"capture.inl",out/"capture",
    "--render-sha",sha256((r/"render.c").read_bytes()).hexdigest(),"--legacy-sha",LEGACY["capture"])
run(sys.executable,e/"stage-replay.py",out/"capture",legacy/"replay.inl",out/"replay","--legacy-sha",LEGACY["replay"])
run(sys.executable,e/"stage-clip.py",out/"replay",r/"scanline.inl",out/"runner")
rr=out/"runner"
for f in ("retained.h","tape.inl"):shutil.copyfile(HOME/f,rr/f)
# Debug font generation is impossible in a command-tape process (emitted glyph
# quads are already in the tape); fail shut if ever used rather than pull an SDK.
patch(rr/"render.c",'#include <hal/font_unscii_16.h>','0')
patch(rr/"render.c",'    if(!t||!t->text||sx<=0||sy<=0)return;',
      '    abort(); /* This is not a live frontend. */\n    if(!t||!t->text||sx<=0||sy<=0)return;')
with (r/"textures.c").open("r+") as f:
    t=f.read();f.seek(0);f.write("#define tmnxTdLookup tmnxUnusedTextureOwnerLookup\n"+t)
patch(rr/"render.c",'#include "ttm-scanline.inl"','static unsigned mPackedCalls,mPackedPixels;\n#include "ttm-scanline.inl"')
patch(r/"lane-kernels.inl","if(tmnxPackedRuns(m,t->width,xOff,width,runs,&n)) {",
    "if(tmnxPackedRuns(m,t->width,xOff,width,runs,&n)) {\n            ++mPackedCalls;mPackedPixels+=width*(unsigned)(yb-yt);")
patch(rr/"tcr2-replay.inl",'#include "capture-fixture.inl"','#include "capture-fixture.inl"\n#include "tape.inl"')
patch(rr/"tcr2-replay.inl",'    if(argc==2&&!strcmp(argv[1],"--synthetic-capture"))',
     '    if(argc>1&&!strcmp(argv[1],"--measure"))return tapeMain(argc-1,argv+1,false);\n    if(argc>1&&!strcmp(argv[1],"--measure-adaptive"))return tapeMain(argc-1,argv+1,true);\n    if(argc==2&&!strcmp(argv[1],"--synthetic-capture"))')
# Either the real C host entry or the synthetic transport uses the exact same renderer.
run("cc","-std=gnu11","-O2","-fno-fast-math","-fno-strict-aliasing","-DTMNX_TCR2_CAPTURE","-DTMNX_TILE_HOST_ONLY",
    "-DTMNX_RASTER_LANES","-DTMNX_DEPTH_LANES","-DTMNX_TD_TARGET","-DTMNX_A8_DEPTH_EXPERIMENT","-DTMNX_SHADER_TABLE","-DTMNX_PACKED_NEAREST_SPANS",
    "-I"+str(r),"-I"+str(plat/"include"),"-I"+str(out),
    rr/"render.c",r/"textures.c",out/"lz11.c","-lm","-lz","-o",out/"host-replay")
