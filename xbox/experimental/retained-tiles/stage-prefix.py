#!/usr/bin/env python3
"""Host-only ordinal checkpoint/suffix oracle; no persistence by renderer default."""
import argparse
import shutil
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("clipped",type=Path);p.add_argument("out",type=Path);a=p.parse_args()
def edit(s,x,y):
    if s.count(x)!=1:raise SystemExit("unrecognized source anchor "+repr(x))
    return s.replace(x,y,1)
r=(a.clipped/"tcr2-replay.inl").read_text()
r=edit(r,'static unsigned tiledW,tiledH;','''static unsigned tiledW,tiledH;
/* Detached offline tests only, never live allocations. */
static unsigned prefixMode,prefixCut;
static uint32_t prefixColor[400*240],prefixDepth[400*240];''')
r=edit(r,'''    for(unsigned i=0;i<replayN;i++){
        ReplayOp *op=replayOps+i;
        target=replayRt[op->id];''','''    unsigned done=0;
    for(unsigned i=0;i<replayN;i++){
        ReplayOp *op=replayOps+i;
        if(prefixMode==1&&done==prefixCut&&op->t==RC_DRAW)break;
        target=replayRt[op->id];''')
r=edit(r,'            C2D_TargetClear(target,op->value);','''            C2D_TargetClear(target,op->value);
            if(prefixMode==2)for(int y=ttmClip.y0;y<ttmClip.y1;y++){
               size_t start=(size_t)(y*400+ttmClip.x0),n=(size_t)(ttmClip.x1-ttmClip.x0)*4u;
               memcpy((uint32_t*)target->frameBuf.colorBuf+start,prefixColor+start,n);
               memcpy((uint32_t*)target->depth+start,prefixDepth+start,n);
            }
            if(prefixMode==2)boundInvalidate(target);''')
r=edit(r,'        }else{\n            RcDraw a;RcState b;','''        }else{
            ++done;
            if(prefixMode==2&&done<=prefixCut)continue;
            RcDraw a;RcState b;''')
r=edit(r,'#include "capture-fixture.inl"','#include "capture-fixture.inl"\n#include "prefix-oracle.inl"')
r=edit(r,'    if(argc==2&&!strcmp(argv[1],"--synthetic-capture"))return syntheticCapture();',
'''    if(argc==2&&!strcmp(argv[1],"--synthetic-capture"))return syntheticCapture();
    if(argc==9&&(!strcmp(argv[1],"--prefix")||!strcmp(argv[1],"--suffix")))
        return prefixCommand(argc,argv);''')
a.out.mkdir(mode=0o700)
for f in ('render.c','ttm-scanline.inl','tcr2-capture.inl','capture-fixture.inl'):
    shutil.copyfile(a.clipped/f,a.out/f)
(a.out/'tcr2-replay.inl').write_text(r)
shutil.copyfile(Path(__file__).with_name('prefix-oracle.inl'),a.out/'prefix-oracle.inl')
