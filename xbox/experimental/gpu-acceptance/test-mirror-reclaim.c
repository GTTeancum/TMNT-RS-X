/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "mirror-reclaim.h"
#include <assert.h>
#include <stdio.h>
enum { M=1024*1024, K=1024, P=4096 };
static TgMirrorRow shelf(unsigned n,unsigned age){return(TgMirrorRow){.bytes=n,.age=age,.resident=true,.retired=true};}
static void quotas(void)
{
    TgMirrorRow r[10]={0};TgMirrorPlan q;
    for(unsigned i=0;i<5;i++)r[i]=shelf(M,10-i);
    /* Independent synthetic quotas, not a measured native workload. */
    const unsigned scroll=5*M/4,busy=3*M/2,room=15*M-5*M;
    assert(tgPlanIdle(r,10,5*M,0,room,6*M,8*M,&q)==TG_RECLAIM_OK&&!q.count);
    assert(tgPlanIdle(r,10,5*M,scroll,room,6*M,8*M,&q)==TG_RECLAIM_OK);
    assert(q.cap_short==scroll-M&&q.free_short==0&&q.count==1&&q.slot[0]==4&&q.planned_bytes==M);
    assert(tgPlanIdle(r,10,5*M,busy,8*M+128*K,6*M,8*M,&q)==TG_RECLAIM_OK);
    assert(q.free_short==busy-128*K&&q.count==2&&q.planned_bytes==2*M);
    assert(tgPlanIdle(r,10,5*M,6*M+128*K+P,room,6*M,8*M,&q)==TG_RECLAIM_IDLE_SHORT&&!q.count);
    assert(tgPlanIdle(r,10,5*M,0,0,6*M,8*M,&q)==TG_RECLAIM_NEED_FLOOR&&!q.count);
    assert(tgPlanIdle(r,10,5*M+P+P,0,room,6*M,8*M,&q)==TG_RECLAIM_BAD);
    assert(tgPlanIdle(r,10,5*M+P,0,room,6*M,8*M,&q)==TG_RECLAIM_OK&&!q.needed);
}
static void protected(void)
{
    TgMirrorRow a[7]={shelf(M,0),shelf(M,1),shelf(M,2),shelf(M,3),shelf(M,4),shelf(M,5),{0}};
    TgMirrorPlan p;
    a[0].selected=true;a[1].leased=true;a[2].invalid=true;a[3].retired=false;
    a[6].selected=true; /* selected not-yet resident descriptor, not a victim */
    assert(tgPlanIdle(a,7,6*M,512*K,13*M,6*M,8*M,&p)==TG_RECLAIM_OK&&p.count==1&&p.slot[0]==4&&p.eligible_bytes==2*M);
    assert(tgPlanIdle(a,7,6*M,3*M,13*M,6*M,8*M,&p)==TG_RECLAIM_IDLE_SHORT&&!p.count);
    assert(a[0].selected&&a[1].leased&&a[2].invalid&&!a[3].retired);
    a[4].selected=true;a[5].invalid=true;
    assert(tgPlanIdle(a,7,6*M,P,13*M,6*M,8*M,&p)==TG_RECLAIM_IDLE_SHORT&&!p.eligible_bytes&&!p.count);
    a[6].leased=true;
    assert(tgPlanIdle(a,7,6*M,P,13*M,6*M,8*M,&p)==TG_RECLAIM_BAD);
}
static void bounded_order(void)
{
    TgMirrorRow a[128]={0};TgMirrorPlan p;
    for(unsigned i=0;i<30;i++)a[i]=shelf(P,i);
    a[99]=shelf(M,128);const unsigned live=30*P+M;
    assert(tgPlanIdle(a,128,live,6*M-live+512*K,20*M,6*M,8*M,&p)==TG_RECLAIM_OK);
    assert(p.count==1&&p.slot[0]==99&&p.planned_bytes==M);
    a[99].leased=true;
    assert(tgPlanIdle(a,128,live,6*M-live+80*K,20*M,6*M,8*M,&p)==TG_RECLAIM_IDLE_SHORT&&!p.count);
    assert(tgPlanIdle(a,129,live,0,20*M,6*M,8*M,&p)==TG_RECLAIM_BAD);
    assert(tgPlanIdle(a,128,live,0,20*M+1,6*M,8*M,&p)==TG_RECLAIM_BAD);
}
int main(void){quotas();protected();bounded_order();puts("PASS: capped pure plan, synthetic pressure scales, all four owner protections, distinct physical floor and book cap");return 0;}
