/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "retire-lease.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    const unsigned cpu=0x1000,a=0x2000,b=0x3000;
    TmnQueueLease p;
    assert(!tmnLeaseInit(&p,cpu,a,a)&&!tmnLeaseInit(&p,cpu+1,a,b));
    assert(tmnLeaseInit(&p,cpu,a,b)&&tmnLeaseReuse(&p));
    assert(!tmnLeaseOpen(&p,cpu,cpu)&&!tmnLeaseOpen(&p,b,a));
    uint64_t id=tmnLeaseOpen(&p,cpu,a); assert(id&&!tmnLeaseReuse(&p));
    assert(!tmnLeaseOpen(&p,cpu,b)&&!tmnLeaseCpu(&p,cpu,cpu,true));
    assert(!tmnLeasePoll(&p,id+1,true)&&!tmnLeasePoll(&p,id,false));
    assert(!tmnLeaseFlip(&p,id,cpu,a,true)&&!tmnLeaseDrop(&p,id,cpu));
    assert(tmnLeasePoll(&p,id,true)&&!tmnLeaseReuse(&p));
    assert(!tmnLeaseFlip(&p,id,cpu,a,false)&&!tmnLeaseFlip(&p,id,b,a,true));
    assert(tmnLeaseFlip(&p,id,cpu,a,true)&&tmnLeaseReuse(&p));
    assert(!tmnLeaseOpen(&p,a,a));id=tmnLeaseOpen(&p,a,b);assert(id==2);
    assert(tmnLeasePoll(&p,id,true)&&!tmnLeaseDrop(&p,id,b)&&tmnLeaseDrop(&p,id,a));
    assert(tmnLeaseCpu(&p,a,cpu,true));
    id=tmnLeaseOpen(&p,cpu,b);assert(id==3);
    tmnLeasePoison(&p);
    assert(!tmnLeaseReuse(&p)&&!tmnLeasePoll(&p,id,true)&&!tmnLeaseOpen(&p,cpu,a));
    assert(tmnLeaseInit(&p,cpu,a,b));
    p.ticket=UINT64_MAX;assert(!tmnLeaseOpen(&p,cpu,a)&&tmnLeaseReuse(&p));
    puts("One-pending lease: no front overwrite, stale drop, early flip/reuse, timeout reuse or wrap");
}
