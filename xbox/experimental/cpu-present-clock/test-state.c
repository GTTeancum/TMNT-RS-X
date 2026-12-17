// SPDX-License-Identifier: GPL-3.0-or-later
#include "present-clock.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>

static TmnxPcCursor cur;
static volatile TmnxPcBuffer out;
enum { HZ = 60000 };
static void reset(void) { cur = (TmnxPcCursor){0}; out = (TmnxPcBuffer){0}; }
static void no_wait(bool publish, uint64_t stamp, unsigned status)
{
    tmnxPcPace(&cur, &out, HZ, publish, stamp, stamp, stamp, stamp, false, status);
}
static void wait(bool publish, uint64_t entry, uint64_t first, uint64_t target, uint64_t end)
{
    tmnxPcPace(&cur,&out,HZ,publish,entry,first,target,end,true,0);
}
static TmnxPcRow row(uint64_t ordinal)
{
    assert(ordinal && ordinal <= out.latest_ordinal && out.latest_ordinal-ordinal < TMNX_PC_CAP);
    TmnxPcRow r = out.rows[(ordinal-1)&(TMNX_PC_CAP-1)];
    assert(r.ordinal==ordinal);
    return r;
}
static void ordering(void)
{
    reset();
    wait(false,1,3,70,73); // before the first actual publish
    assert(!out.latest_ordinal);
    wait(true,100,105,135,141);
    TmnxPcRow a=row(1);
    assert(a.flags==TMNX_PC_ANCHOR && a.cpu_publish_qpc==100 && out.qpc_hz==HZ &&
           a.after_copy_ticks==0 && a.standalone_ticks==0 && a.overshoot_ticks==0 && !a.wait_calls);
    wait(false,151,155,162,165);
    assert(out.latest_ordinal==1);
    wait(true,200,201,211,211);
    TmnxPcRow z=row(2);
    assert(z.flags==TMNX_PC_STANDALONE && z.wait_calls==2 && z.cpu_publish_qpc==200);
    assert(z.after_copy_ticks==30 && z.standalone_ticks==7 && z.overshoot_ticks==9);
    assert(z.cpu_publish_qpc-a.cpu_publish_qpc-z.after_copy_ticks==70);
    no_wait(true,220,0);
    z=row(3);
    assert(z.flags==0 && z.wait_calls==1 && z.after_copy_ticks==10 && !z.overshoot_ticks);
}
static void scheduling(void)
{
    reset();
    tmnxPcPace(&cur,&out,HZ,true,100,101,120,120,true,TMNX_PC_RESET);
    tmnxPcPace(&cur,&out,HZ,false,200,200,150,200,false,TMNX_PC_LATE);
    no_wait(true,300,0);
    TmnxPcRow r=row(2);
    assert(r.flags==(TMNX_PC_STANDALONE|TMNX_PC_RESET|TMNX_PC_LATE));
    assert(r.after_copy_ticks==19 && !r.standalone_ticks && r.wait_calls==1);
    no_wait(true,301,0);
    r=row(3);assert(!r.flags && !r.wait_calls && !r.after_copy_ticks);
}
static void invalid_clock(void)
{
    reset();no_wait(true,0,0); // zero can be the genuine first timestamp
    assert(row(1).flags==TMNX_PC_ANCHOR);
    no_wait(true,0,0);assert(row(2).flags==TMNX_PC_CLOCK);
    no_wait(true,20,0);assert(row(3).flags==TMNX_PC_CLOCK);
    reset();wait(true,20,21,30,31);
    no_wait(false,29,0);no_wait(true,50,0);
    assert(row(2).flags & TMNX_PC_CLOCK);
    assert(!row(2).wait_calls && !row(2).after_copy_ticks);
    reset();no_wait(true,10,0);
    wait(false,40,45,50,47);no_wait(true,60,0);
    assert(row(2).flags & TMNX_PC_CLOCK);
    reset();no_wait(true,10,0);
    tmnxPcPace(&cur,&out,1000,true,20,20,20,20,false,0);
    assert(row(2).flags & TMNX_PC_CLOCK);
    reset();tmnxPcPace(&cur,&out,0,true,10,10,10,10,false,0);
    assert(row(1).flags==(TMNX_PC_ANCHOR|TMNX_PC_CLOCK) && !out.qpc_hz);
    reset();no_wait(true,10,0);
    tmnxPcPace(&cur,&out,HZ+1,true,20,20,20,20,false,0);
    assert(row(2).flags==TMNX_PC_CLOCK && out.qpc_hz==HZ);
}
static void bounds(void)
{
    reset();
    wait(true,1,10,UINT64_C(4294967350),UINT64_C(4294967351));
    no_wait(true,UINT64_C(4294967400),0);
    assert(row(2).flags==TMNX_PC_RANGE && !row(2).after_copy_ticks && !row(2).overshoot_ticks);
    no_wait(true,UINT64_C(4294967500),0);assert(row(3).flags==0);
    reset();wait(true,1,2,4,UINT64_C(4294967300));
    no_wait(true,UINT64_C(4294967500),0);
    assert(row(2).flags==TMNX_PC_RANGE && !row(2).after_copy_ticks);
    reset();no_wait(true,1,0);
    for(uint64_t i=0;i<(uint64_t)UINT16_MAX+1;i++) wait(false,2+i*4,3+i*4,5+i*4,5+i*4);
    no_wait(true,UINT64_C(500000),0);
    assert(row(2).flags==(TMNX_PC_RANGE|TMNX_PC_STANDALONE) && !row(2).wait_calls);
}
static void ring(void)
{
    reset();
    for(uint64_t i=1;i<=TMNX_PC_CAP+91;i++) no_wait(true,i*29,0);
    assert(out.latest_ordinal==TMNX_PC_CAP+91);
    for(uint64_t i=92;i<=out.latest_ordinal;i++) {
        TmnxPcRow r=row(i);
        assert(!r.flags && r.cpu_publish_qpc==i*29 && !r.wait_calls);
    }
    assert(out.rows[0].ordinal==TMNX_PC_CAP+1);
    cur.ordinal=UINT64_MAX;
    no_wait(true,UINT64_MAX,0);
    assert(cur.bad_clock && out.latest_ordinal==TMNX_PC_CAP+91);
}
int main(void)
{
    ordering();scheduling();invalid_clock();bounds();ring();
    puts("PASS interval/order/wait/overshoot, clock/frequency loss, overflow/recovery, rolling retention");
    return 0;
}
