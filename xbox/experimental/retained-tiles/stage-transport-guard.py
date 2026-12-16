#!/usr/bin/env python3
"""Add explicit disk/write/close guards without changing the TCR2 wire."""
from pathlib import Path
import argparse, hashlib, shutil
p=argparse.ArgumentParser()
p.add_argument("donor",type=Path);p.add_argument("out",type=Path);a=p.parse_args()
src=a.donor/"tcr2-capture.inl"; raw=src.read_bytes()
if hashlib.sha256(raw).hexdigest()!="27dd740722aad200d3fd0d736a5ec5527c0fdf50bcd9e4827dd65fe8beee947d":
    raise SystemExit("unexpected transport donor")
r=raw.decode()
def edit(x,y):
    global r
    if r.count(x)!=1:raise SystemExit("unsupported transport anchor "+repr(x))
    r=r.replace(x,y,1)
edit("#ifdef TMNX_XBOX",'''#include "capture-budget.h"
static TcBudget tcBudget;
#if defined(TMNX_XBOX)&&defined(TMNX_TCR2_TEST_HOOKS)
#error Synthetic sink faults must never be enabled in target code
#endif
#ifdef TMNX_XBOX''')
edit("static HANDLE rcSink=INVALID_HANDLE_VALUE;",'''static HANDLE rcSink=INVALID_HANDLE_VALUE;
static bool rcStorage(unsigned parts){
    ULARGE_INTEGER f={0};
    bool known=GetDiskFreeSpaceExA("E:\\\\",&f,NULL,NULL)!=0;
    return tcRoom(&tcBudget,known,(uint64_t)f.QuadPart,parts);
}''')
edit("static void rcClose(void){CloseHandle(rcSink);rcSink=INVALID_HANDLE_VALUE;}",'''static bool rcClose(void){
    IO_STATUS_BLOCK result;
    bool flush=NT_SUCCESS(NtFlushBuffersFile(rcSink,&result));
    bool closed=CloseHandle(rcSink)!=0;
    rcSink=INVALID_HANDLE_VALUE;
    return flush&&closed;
}''')
edit("static FILE *rcSink;",'''static FILE *rcSink;
#ifdef TMNX_TCR2_TEST_HOOKS
static uint64_t testFree=UINT64_MAX;
static unsigned testShort,testClose,testUnknown;
#endif
static bool rcStorage(unsigned parts){
#ifdef TMNX_TCR2_TEST_HOOKS
    return tcRoom(&tcBudget,!testUnknown,testFree,parts);
#else
    return tcRoom(&tcBudget,true,UINT64_MAX,parts);
#endif
}''')
edit("static bool rcWrite(const void*p,unsigned n){return fwrite(p,1,n,rcSink)==n;}",'''static bool rcWrite(const void*p,unsigned n){
#ifdef TMNX_TCR2_TEST_HOOKS
    if(testShort&&n>1)return fwrite(p,1,n-1,rcSink)==n;
#endif
    return fwrite(p,1,n,rcSink)==n;
}''')
edit("static void rcClose(void){fclose(rcSink);rcSink=NULL;}",'''static bool rcClose(void){
    bool flush=fflush(rcSink)==0, closed=fclose(rcSink)==0;
    rcSink=NULL;
#ifdef TMNX_TCR2_TEST_HOOKS
    if(testClose)return false;
#endif
    return flush&&closed;
}''')
edit('    if(n>RC_LIMIT-rcBytes||!rcWrite(p,n)){rcGood=false;return;}\n    rcBytes+=n;', '''    if(!tcCharge(&tcBudget,n)){rcGood=false;return;}
    bool done=rcWrite(p,n);tcWrote(&tcBudget,n,done);
    if(!done){rcGood=false;return;}
    rcBytes=tcBudget.emitted;''')
edit('    rcD=rcT=rcF=rcBytes=0;++rcIndex;--rcLeft;\n    if(!(rcActive=rcGood=rcOpen(rcRole,rcIndex))){',
'''    rcD=rcT=rcF=rcBytes=0;tcBegin(&tcBudget);++rcIndex;
    bool hasSpace=rcStorage(rcLeft);--rcLeft;
    if(!(rcActive=rcGood=hasSpace&&rcOpen(rcRole,rcIndex))){
        if(hasSpace)tcReject(&tcBudget,TC_OPEN_FAILED);
        WR_TEXT("TMNXTILEIO|v1|fault|role=%u|part=%u|frame=%u|reason=%u|attempted=%u|run=%u\\n",
                rcRole,rcIndex,rcFrame,tcBudget.why,tcBudget.file,tcBudget.charged);''')
edit('    rcClose();\n    WR_TEXT(','''    bool flushedClosed=rcClose();
    rcGood=tcClose(&tcBudget,flushedClosed,flushedClosed,rcGood);
    if(!rcGood)WR_TEXT("TMNXTILEIO|v1|fault|role=%u|part=%u|frame=%u|reason=%u|attempted=%u|run=%u\\n",
                      rcRole,rcIndex,rcFrame,tcBudget.why,tcBudget.file,tcBudget.charged);
    WR_TEXT(''')
a.out.mkdir(mode=0o700)
shutil.copyfile(a.donor/"render.c",a.out/"render.c")
shutil.copyfile(Path(__file__).with_name("capture-budget.h"),a.out/"capture-budget.h")
(a.out/"tcr2-capture.inl").write_text(r)
