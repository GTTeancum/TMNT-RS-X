#!/usr/bin/env python3
"""Generate private alternate driver entrypoints; does not link/adopt them."""
from pathlib import Path
import argparse,hashlib,shutil
p=argparse.ArgumentParser()
p.add_argument("donor",type=Path)
p.add_argument("out",type=Path)
a=p.parse_args()
raw=(a.donor/"driver.c").read_bytes()
if hashlib.sha256(raw).hexdigest()!="62d526dddddc6b4d5dfc5dc65b478d07a99bdd022d6589ab07276447e28b6816":
    raise SystemExit("unreviewed driver")
s=raw.decode()
def edit(old,new):
    global s
    if s.count(old)!=1:raise SystemExit("driver anchor changed: "+old)
    s=s.replace(old,new,1)
edit('static bool initialized,poisoned;', '''static bool initialized,poisoned;
#ifdef TMNX_GPU_ONE_PENDING
#include "retire-lease.h"
#include "retire-native.h"
static TmnQueueLease leases;
static bool leaseActive;
static DWORD submitAt;
static unsigned submittedPage;
static uint32_t scanOwner(void){return VIDEOREG(0x00600800u)&0x03ffffffu;}
#endif''')
edit('void nvl_drv_free(void *p){if(p&&!poisoned)MmFreeContiguousMemory(p);}', '''void nvl_drv_free(void *p){
#ifdef TMNX_GPU_ONE_PENDING
    /* Exceptional unresolved retirement: quarantine, never free speculatively.
       A production caller must normally join before invoking any mutator. */
    if(leaseActive&&!tmnLeaseReuse(&leases))return;
#endif
    if(p&&!poisoned)MmFreeContiguousMemory(p);
}''')
edit('    if(!initialized||poisoned)return;\n    if(!tmnxWholeCpuScanout()){','''    if(!initialized||poisoned)return;
#ifdef TMNX_GPU_ONE_PENDING
    if(leaseActive&&!tmnLeaseReuse(&leases))return;
#endif
    if(!tmnxWholeCpuScanout()){''')
edit('    pb_kill();initialized=false;','''    pb_kill();initialized=false;
#ifdef TMNX_GPU_ONE_PENDING
    leaseActive=false;
#endif''')
edit('bool nvl_whole_run(const NvlQueued *q,unsigned n,const uint32_t palette[NVL_PALETTES][256],unsigned np,const NvlSeed *whole,uint32_t *screen,uint64_t *pack_ticks){',
'''static bool nvlWholeSend(const NvlQueued *q,unsigned n,const uint32_t palette[NVL_PALETTES][256],unsigned np,const NvlSeed *whole,uint32_t *screen,uint64_t *pack_ticks,unsigned *pageIndex){''')
edit('    if(!waitIdle()){poisoned=true;return false;}\n    *screen=dst;nvPageNext=next;\n    return true;\n}',
'''    *screen=dst;*pageIndex=next;
    return true;
}
bool nvl_whole_run(const NvlQueued *q,unsigned n,const uint32_t palette[NVL_PALETTES][256],unsigned np,const NvlSeed *whole,uint32_t *screen,uint64_t *pack_ticks){
#ifdef TMNX_GPU_ONE_PENDING
    if(leaseActive)return false; /* Do not mix callers on the same FIFO. */
#endif
    unsigned next;
    if(!nvlWholeSend(q,n,palette,np,whole,screen,pack_ticks,&next))return false;
    if(!waitIdle()){poisoned=true;return false;}
    nvPageNext=next;return true;
}
#ifdef TMNX_GPU_ONE_PENDING
bool nvlAsyncBegin(uint32_t cpu){
    if(!initialized||poisoned||leaseActive||scanOwner()!=cpu||pb_busy()||
       !tmnLeaseInit(&leases,cpu,pa(nvPage[0]),pa(nvPage[1])))return false;
    leaseActive=true;return true;
}
uint64_t nvlAsyncSubmit(const NvlQueued *q,unsigned n,const uint32_t palette[NVL_PALETTES][256],unsigned np,const NvlSeed *whole,uint64_t *pack_ticks){
    if(!leaseActive||poisoned||!tmnLeaseReuse(&leases)||pb_busy())return 0;
    const unsigned next=nvPageNext^1u;
    const uint32_t expected=pa(nvPage[next]);uint32_t sent=0;
    const uint64_t ticket=tmnLeaseOpen(&leases,scanOwner(),expected);if(!ticket)return 0;
    if(!nvlWholeSend(q,n,palette,np,whole,&sent,pack_ticks,&submittedPage)||
       sent!=expected||submittedPage!=next){
        tmnLeasePoison(&leases);poisoned=true;return 0;
    }
    submitAt=GetTickCount();return ticket;
}
enum TmnNativePoll nvlAsyncPoll(uint64_t ticket){
    if(!leaseActive||poisoned||!ticket||leases.ticket!=ticket||leases.state==TMN_EMPTY)return TMN_NATIVE_FAULT;
    if(leases.state==TMN_READY)return TMN_NATIVE_READY;
    if(pb_busy()){
      if(GetTickCount()-submitAt<=2500)return TMN_NATIVE_BUSY;
      tmnLeasePoison(&leases);poisoned=true;return TMN_NATIVE_FAULT;
    }
    __asm__ volatile("sfence":::"memory");
    return tmnLeasePoll(&leases,ticket,true)?TMN_NATIVE_READY:TMN_NATIVE_FAULT;
}
bool nvlAsyncFlip(uint64_t ticket){
    if(nvlAsyncPoll(ticket)!=TMN_NATIVE_READY)return false;
    const uint32_t old=scanOwner(),next=leases.render;
    if(old!=leases.front||old==next)return false;
    /* HAL runtime still owns the only true vblank-start-register change. */
    if(!tmnxWholeFlip(next)||!tmnLeaseFlip(&leases,ticket,old,scanOwner(),true)){
        tmnLeasePoison(&leases);poisoned=true;return false;
    }
    nvPageNext=submittedPage;return true;
}
bool nvlAsyncDrop(uint64_t ticket){
    return nvlAsyncPoll(ticket)==TMN_NATIVE_READY&&tmnLeaseDrop(&leases,ticket,scanOwner());
}
bool nvlAsyncMutationAllowed(void){
    return !poisoned&&(!leaseActive||(tmnLeaseReuse(&leases)&&scanOwner()==leases.front));
}
bool nvlAsyncObserveCpu(uint32_t previous){
    /* Called by the sole runtime owner immediately after its already
       edge-validated CPU publish, never used to write the register. */
    return !poisoned&&leaseActive&&tmnLeaseCpu(&leases,previous,scanOwner(),true);
}
#endif''')
edit('  if(!initialized||poisoned||!waitIdle())return false;','''#ifdef TMNX_GPU_ONE_PENDING
  if(!nvlAsyncMutationAllowed())return false;
#endif
  if(!initialized||poisoned||!waitIdle())return false;''')
a.out.mkdir(mode=0o700)
(a.out/"driver.c").write_text(s)
for f in ("retire-lease.h","retire-native.h"):
    shutil.copyfile(Path(__file__).with_name(f),a.out/f)
