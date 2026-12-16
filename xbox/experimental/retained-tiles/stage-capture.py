#!/usr/bin/env python3
"""Source-only opt-in TCR2 transport from an explicitly pinned CPU renderer."""
import argparse
import hashlib
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("renderer",type=Path);p.add_argument("legacy_capture",type=Path)
p.add_argument("fresh",type=Path);p.add_argument("--render-sha",required=True)
p.add_argument("--legacy-sha",required=True);a=p.parse_args()
def exact(src,digest):
    b=src.read_bytes()
    if hashlib.sha256(b).hexdigest()!=digest:raise SystemExit("donor mismatch")
    return b.decode()
def replace(s,x,y):
    if s.count(x)!=1:raise SystemExit("unsupported source anchor "+repr(x))
    return s.replace(x,y,1)
s=exact(a.renderer,a.render_sha)
old=exact(a.legacy_capture,a.legacy_sha)
start=old.index('enum { RC_CLEAR')
end=old.index('#undef WR_TEXT',start)
r=old[start:end]
r=replace(r,'RC_DRAW,RC_TARGET,RC_VERIFY,RC_DONE };','RC_DRAW,RC_TARGET,RC_VERIFY,RC_DONE,RC_PACKED,RC_PLANES };')
r=replace(r,'static bool rcArmed,rcAttempted,rcActive,rcGood;','''static bool rcActive,rcGood;
static unsigned rcLeft,rcRole,rcIndex,rcSeen,rcNextRole,rcNextCount;
static unsigned rcLatest[4];
bool tmnxTileCaptureLatest(unsigned *stamp,unsigned *role,unsigned *part,unsigned *renderFrame){
    if(!rcLatest[0]||!stamp||!role||!part||!renderFrame)return false;
    *stamp=rcLatest[0];*role=rcLatest[1];*part=rcLatest[2];*renderFrame=rcLatest[3];
    return true;
}
/* Capture adapter only. Caller is an ordinary passive game observer; no
   gameplay flag or register/memory input exists. Arm at a frame boundary. */
bool tmnxTileCaptureRequest(unsigned role,unsigned frames){
    if(role<1||role>3||frames<1||frames>4||rcActive||rcLeft||rcNextCount||
       (rcSeen&(1u<<role)))return false;
    rcNextRole=role;rcNextCount=frames;return true;
}''')
lo=r.index('#ifdef TMNX_CAPTURE_SCENARIOS')
hi=r.index('static void rcSend',lo)
r=r[:lo]+r[hi:]
r=replace(r,'    rcSend(t->data,t->size);','''    const TmTd *m=tmnxTdLookup(t->data);
    if(m){
        /* The retained TD01 store owns a small handle, not raw texels.
           Save the original immutable dictionary transparently. */
        if(t->fmt!=GPU_L8||m->raw!=t->size||m->shift<3||m->shift>9||
           !m->keys||!m->blocks||m->bytes<1||m->bytes>2||
           m->cols<1||m->cols>(m->raw>>m->shift)){rcGood=false;return 0;}
        unsigned n=36u+(m->raw>>m->shift)*m->bytes+(m->cols<<m->shift);
        const uint8_t *base=m->keys-36;
        if(n>=m->raw||m->blocks!=base+36u+(m->raw>>m->shift)*m->bytes||
           td_rd(base+28)!=n){rcGood=false;return 0;}
        RC_ARRAY(RC_PACKED,n);rcSend(base,n);
    }else{RC_ARRAY(RC_PACKED,0u);rcSend(t->data,t->size);}''')
r=replace(r,'    if(!rcActive||!rcGood)return;\n    if(++rcD','    if(!rcActive||!rcGood||target!=top)return;\n    if(++rcD')
r=replace(r,'    if(!rcActive||!rcGood)return;\n    unsigned rt=rcId(t,false);','    if(!rcActive||!rcGood||t!=top)return;\n    unsigned rt=rcId(t,false);')
r=replace(r,'    RC_ARRAY(RC_VERIFY,i,rcHash(t->frameBuf.colorBuf,n),rcHash((uint32_t*)t->depth,n));','''    RC_ARRAY(RC_PLANES,i);
    rcSend(t->frameBuf.colorBuf,n*4u);
    rcSend(t->depth,n*4u);
    RC_ARRAY(RC_VERIFY,i,rcHash(t->frameBuf.colorBuf,n),rcHash((uint32_t*)t->depth,n));''')
begin=r.index('static void tmnxCaptureBegin')
r=r[:begin]+'''static void tmnxCaptureBegin(void){
    ++rcFrame;
    if(rcNextCount){
        rcLeft=rcNextCount;rcRole=rcNextRole;rcNextCount=0;
        rcSeen|=1u<<rcRole;rcIndex=0;
    }
    if(!rcLeft)return;
    rcD=rcT=rcF=rcBytes=0;++rcIndex;--rcLeft;
    if(!(rcActive=rcGood=rcOpen(rcRole,rcIndex))){
        rcLeft=0;
        WR_TEXT("TMNXTILE|v2|fault|role=%u|part=%u|frame=%u\\n",rcRole,rcIndex,rcFrame);
        return;
    }
    RC_ARRAY(0x31524354u,2u,rcFrame);
}
static void tmnxCaptureEnd(void){
    if(!rcActive)return;
    if(!rcD||!rcF||!top||!topDirty||top->logicalW!=400||top->logicalH!=240)rcGood=false;
    for(unsigned i=0;i<rcF;i++)if(rcTargets[i].t)rcVerify(i);
    RC_ARRAY(RC_DONE,rcD,rcT,rcF);
    rcClose();
    WR_TEXT("TMNXTILE|v2|closed|role=%u|part=%u|frame=%u|ok=%u|draws=%u|textures=%u|bytes=%u\\n",
            rcRole,rcIndex,rcFrame,rcGood,rcD,rcT,rcBytes);
    if(!rcGood)rcLeft=0;
    else{++rcLatest[0];rcLatest[1]=rcRole;rcLatest[2]=rcIndex;rcLatest[3]=rcFrame;}
    rcActive=false;
}
#undef WR_TEXT
#undef RC_ARRAY
'''
prefix=r'''/* Private bounded diagnostics only. Never ordinary renderer input. */
#ifndef TMNX_TCR2_CAPTURE
#error Use explicit separate capture build
#endif
#ifdef TMNX_XBOX
#include <windows.h>
#include <xboxkrnl/xboxkrnl.h>
#define WR_TEXT(...) DbgPrint(__VA_ARGS__)
static HANDLE rcSink=INVALID_HANDLE_VALUE;
static bool rcOpen(unsigned role,unsigned part){
    char path[]="E:\\tmnt-tile-00.bin";
    path[13]=(char)('0'+role);path[14]=(char)('0'+part);
    rcSink=CreateFileA(path,GENERIC_WRITE,0,NULL,CREATE_NEW,
                       FILE_ATTRIBUTE_NORMAL,NULL);
    return rcSink!=INVALID_HANDLE_VALUE;
}
static bool rcWrite(const void*p,unsigned n){
    DWORD count=0;return WriteFile(rcSink,p,n,&count,NULL)&&count==n;
}
static void rcClose(void){CloseHandle(rcSink);rcSink=INVALID_HANDLE_VALUE;}
#else
#include <stdio.h>
#define WR_TEXT(...) fprintf(stderr,__VA_ARGS__)
static FILE *rcSink;
static bool rcOpen(unsigned role,unsigned part){
    char p[48];snprintf(p,sizeof p,"host-tile-%u%u.bin",role,part);
    return (rcSink=fopen(p,"wbx"))!=NULL;
}
static bool rcWrite(const void*p,unsigned n){return fwrite(p,1,n,rcSink)==n;}
static void rcClose(void){fclose(rcSink);rcSink=NULL;}
#endif
'''
s=replace(s,'static void paint(const Draw*d) {','#include "tcr2-capture.inl"\nstatic void paint(const Draw*d) {')
s=replace(s,'    if(t&&!t->data)return;','    if(t&&!t->data)return;\n    tmnxCapturePaint(d);')
s=replace(s,'    const size_t n=(size_t)t->logicalW*t->logicalH;','    tmnxCaptureClear(t,c);\n    const size_t n=(size_t)t->logicalW*t->logicalH;')
s=replace(s,'    if(target==t){C2D_Flush();target=NULL;}','    if(target==t){C2D_Flush();target=NULL;}\n    tmnxCaptureDeleted(t);')
s=replace(s,'    (void)flags;C2D_Flush();rasterTicks=0;','    (void)flags;C2D_Flush();tmnxCaptureBegin();rasterTicks=0;')
s=replace(s,'    rasterMs=(float)((double)rasterTicks/CPU_TICKS_PER_MSEC);','    tmnxCaptureEnd();\n    rasterMs=(float)((double)rasterTicks/CPU_TICKS_PER_MSEC);')
a.fresh.mkdir(mode=0o700)
(a.fresh/"render.c").write_text(s)
(a.fresh/"tcr2-capture.inl").write_text(prefix+r)
