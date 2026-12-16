#!/usr/bin/env python3
"""Offline CPU packed-span TCR2 replay with raw RGBA/D24 equality."""
import argparse,hashlib,shutil
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("capture",type=Path);p.add_argument("legacy",type=Path)
p.add_argument("out",type=Path);p.add_argument("--legacy-sha",required=True)
a=p.parse_args()
raw=a.legacy.read_bytes()
if hashlib.sha256(raw).hexdigest()!=a.legacy_sha:raise SystemExit("wrong donor")
r=raw.decode()
def edit(x,y):
    global r
    if r.count(x)!=1:raise SystemExit("bad anchor "+repr(x))
    r=r.replace(x,y,1)
edit('static C3D_Tex replayTex[RC_TEXTURES];','''static C3D_Tex replayTex[RC_TEXTURES];
static TmTd replayCompact[RC_TEXTURES];
static unsigned unpackedCount;
static const void *fixtureOwned;
static TmTd fixtureMap;
const TmTd *tmnxTdLookup(const void *p){
    if(p&&fixtureOwned==p)return &fixtureMap;
    if(p)for(unsigned i=0;i<RC_TEXTURES&&i<unpackedCount;i++)
        if(replayTex[i].data==p&&replayCompact[i].keys)return &replayCompact[i];
    return NULL;
}''')
edit('integer(&a)&&a==1u&&integer(&replayFrame)','integer(&a)&&a==2u&&integer(&replayFrame)')
edit('            const uint8_t *ptr=bytes(d);SAFE(ptr);','''            uint32_t tag,n;
            SAFE(integer(&tag)&&tag==RC_PACKED&&integer(&n)&&(!n||(c==GPU_L8&&n<d)));
            const uint8_t *ptr=bytes(n?n:d);SAFE(ptr);
            if(n)SAFE(td_open(replayCompact+replayNt,ptr,n,d));
            unpackedCount=replayNt+1;''')
edit('        SAFE(integer(&i)&&i<replayNr&&!(verified&(1u<<i))&&integer(&e));','''        if(t==RC_PLANES){
            SAFE(integer(&i)&&i<replayNr&&!(verified&(1u<<i))&&replayN>1u);
            size_t count=(size_t)replayRt[i]->logicalW*replayRt[i]->logicalH;
            op->id=i;op->p=bytes((unsigned)count*4);op->q=bytes((unsigned)count*4);
            SAFE(op->p&&op->q);continue;
        }
        SAFE(integer(&i)&&i<replayNr&&!(verified&(1u<<i))&&integer(&e));''')
edit('    unsigned verified=0;','    unsigned verified=0,rawVerified=0;')
edit('verified==((1u<<c)-1u)','verified==((1u<<c)-1u)&&rawVerified==verified')
edit('            op->id=i;op->p=bytes((unsigned)count*4);','            SAFE(!(rawVerified&(1u<<i)));rawVerified|=1u<<i;\n            op->id=i;op->p=bytes((unsigned)count*4);')
edit('        }else if(op->t==RC_VERIFY){','''        }else if(op->t==RC_PLANES){
            if(check&&(memcmp(target->frameBuf.colorBuf,op->p,pixels*4)||
                       memcmp(target->depth,op->q,pixels*4))){
                TMNX_BAD("raw plane mismatch in target %u\\n",op->id);return false;
            }
        }else if(op->t==RC_VERIFY){''')
defn='''/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_TILE_HOST_ONLY
#error This replayer is offline host proof only
#endif
#undef main
#define main legacyReplayMain
'''
end='''#undef main
#include "capture-fixture.inl"
int main(int argc,char **argv){
    if(argc==2&&!strcmp(argv[1],"--synthetic-capture"))return syntheticCapture();
    return legacyReplayMain(argc,argv);
}
'''
a.out.mkdir(mode=0o700)
for f in ('tcr2-capture.inl','render.c'):
    shutil.copyfile(a.capture/f,a.out/f)
with (a.out/'render.c').open('a')as f:f.write('\n#include "tcr2-replay.inl"\n')
(a.out/'tcr2-replay.inl').write_text(defn+r+end)
shutil.copyfile(Path(__file__).with_name('capture-fixture.inl'),a.out/'capture-fixture.inl')
