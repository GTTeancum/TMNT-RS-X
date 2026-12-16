#!/usr/bin/env python3
"""Real target compiler guards: legacy clip no-op must not build this proof."""
from pathlib import Path
import sys,re,subprocess
base=Path(sys.argv[1]).resolve(strict=True)
shader=Path(sys.argv[2]).resolve(strict=True)
cmd=["nxdk-cc","-std=gnu11","-DTMNX_GPU_ONE_PENDING","-DTMNX_PRIVATE_COMBAT_PROOF",
     "-I"+str(shader.parent),"-I"+str(base/"ticket"),"-I"+str(base/"donor"),str(base/"ticket/driver.c")]
bad=subprocess.run([*cmd,"-fsyntax-only"],text=True,capture_output=True)
assert bad.returncode and "Private proof needs the published ARGB window clip" in bad.stderr
check=subprocess.check_output([*cmd,"-DTMNX_SINGLE_ARGB","-E","-P"],text=True)
# Validate selected lower-level methods, address mode, live output dimensions
# and restoration. This is command generation, not an emulated proof.
clip=check.split("static uint32_t *clipDisplay",1)[1].split("static uint32_t *clearColor",1)[0]
clip="".join(clip.split()).lower()
assert "for(unsignedi=0;i<8;i++)" in clip
assert "0x000002c0+4*i,(w-1u)<<16" in clip and "0x000002e0+4*i,(h-1u)<<16" in clip
f="".join(check.split("static uint32_t *finishDisplay(uint32_t *p",1)[1].split("return p;",1)[0].split())
assert "p=drawSurface(p,3,dst,640,480,2560);p=clipDisplay(p,640,480);" in f
assert "p=drawSurface(p,9,0u,400,240,1600);p=clipDisplay(p,400,240);" in f
assert re.search(r"constunsignedpacked=0x0*12;",f,re.IGNORECASE), "no intended ARGB context"
print("scanout: omitted ARGB flag hard-fails; 8 actual horizontal/vertical clip slots; 640x480 ARGB restores 400x240")
