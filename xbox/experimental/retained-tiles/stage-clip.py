#!/usr/bin/env python3
"""Only offline clipped replay: preserve the normal renderer's sample phase."""
import argparse
from pathlib import Path
import shutil
p=argparse.ArgumentParser()
p.add_argument("replay",type=Path);p.add_argument("scanline",type=Path);p.add_argument("out",type=Path)
a=p.parse_args()
def edit(s,x,y,n=1):
    if s.count(x)!=n:raise SystemExit("unsupported donor: "+repr(x))
    return s.replace(x,y)
s=(a.replay/"render.c").read_text()
k=a.scanline.read_text();r=(a.replay/"tcr2-replay.inl").read_text()
s=edit(s,'#include "scanline.inl"','''#include <limits.h>
static struct { int x0,y0,x1,y1,globalX; bool enabled,fault; } ttmClip;
static int ttmFixedStart(float origin,float ax,const Draw *d,int x){
    int from=ttmClip.enabled?ttmClip.globalX:x;
    int step=fixed(ax/d->w);
    int first=fixed(origin+((float)from+0.5f-d->left)*ax/d->w);
    int64_t pos=(int64_t)first+(int64_t)(x-from)*step;
    /* Diagnostic no wrap or new behavior on an unqualified coordinate. */
    if(pos<INT_MIN||pos>INT_MAX){ttmClip.fault=true;return 0;}
    return (int)pos;
}
#include "ttm-scanline.inl"''')
s=edit(s,'    const int xl=clipFrom(x0,stride),xr=clipFrom(x1,stride),yt=clipFrom(y0,hgt),yb=clipFrom(y1,hgt);',
'''    int xl=clipFrom(x0,stride),xr=clipFrom(x1,stride),yt=clipFrom(y0,hgt),yb=clipFrom(y1,hgt);
    ttmClip.globalX=xl;
    if(ttmClip.enabled){
        if(xl<ttmClip.x0)xl=ttmClip.x0;if(xr>ttmClip.x1)xr=ttmClip.x1;
        if(yt<ttmClip.y0)yt=ttmClip.y0;if(yb>ttmClip.y1)yb=ttmClip.y1;
    }''')
anchor='fixed(originX+((float)xl+0.5f-d->left)*ax/d->w)'
s=edit(s,anchor,'ttmFixedStart(originX,ax,d,xl)')
k=edit(k,anchor,'ttmFixedStart(originX,ax,d,xl)',2)
r=edit(r,'    uint32_t c=0,d=0;\n    if(!playReplay(1,&c,&d))return 3;', '''    uint32_t c=0,d=0;
    if(!playReplay(1,&c,&d))return 3;
    if(tiledW){
        if(replayNr!=1||replayRt[0]->logicalW!=400||replayRt[0]->logicalH!=240)return 5;
        const ReplayOp *expected=NULL;
        for(unsigned i=0;i<replayN;i++)if(replayOps[i].t==RC_PLANES)expected=replayOps+i;
        if(!expected)return 5;
        ttmClip.enabled=true;
        for(unsigned y=0;y<240;y+=tiledH)for(unsigned x=0;x<400;x+=tiledW){
            ttmClip.x0=x;ttmClip.y0=y;ttmClip.x1=x+tiledW<400?x+tiledW:400;
            ttmClip.y1=y+tiledH<240?y+tiledH:240;
            /* Carry neither full state nor private cache between independent
              bands. This proves clipping, not the temporal algorithm speed. */
            boundInvalidate(replayRt[0]);
            if(!playReplay(0,&c,&d)||ttmClip.fault)return 6;
            for(int j=ttmClip.y0;j<ttmClip.y1;j++){
              size_t off=(400u*j+x)*4u,bytes=(ttmClip.x1-ttmClip.x0)*4u;
              if(memcmp((const uint8_t*)replayRt[0]->frameBuf.colorBuf+off,expected->p+off,bytes)||
                 memcmp((const uint8_t*)replayRt[0]->depth+off,expected->q+off,bytes)){
                 TMNX_BAD("clipped replay mismatch at band %u,%u size %u,%u\\n",x,y,tiledW,tiledH);return 7;
              }
            }
        }
        printf("offline clipped exact RGBA+D24: native frame %u bands %ux%u; no speed claim\\n",replayFrame,tiledW,tiledH);
        return 0;
    }''')
r=edit(r,'static bool playReplay(int check','static unsigned tiledW,tiledH;\nstatic bool playReplay(int check')
r=edit(r,'    if(argc==2&&!strcmp(argv[1],"--synthetic-capture"))return syntheticCapture();','''    if(argc==2&&!strcmp(argv[1],"--synthetic-capture"))return syntheticCapture();
    if(argc==5&&!strcmp(argv[1],"--band")){
        tiledW=(unsigned)atoi(argv[3]);tiledH=(unsigned)atoi(argv[4]);
        if(!tiledW||!tiledH||tiledW>400||tiledH>240)return 2;
        return replay_main(1,argv[2],NULL);
    }''')
a.out.mkdir(mode=0o700)
(a.out/"render.c").write_text(s);(a.out/"ttm-scanline.inl").write_text(k)
(a.out/"tcr2-replay.inl").write_text(r)
for x in ("tcr2-capture.inl","capture-fixture.inl"):shutil.copyfile(a.replay/x,a.out/x)
