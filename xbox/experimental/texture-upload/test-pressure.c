/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../renderer/code/render/pressure-window.h"
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "../renderer/code/render/reservation.h"
enum { K=1024 };
/* Independent model: three unrelated adjacent frames have a fixed always-
   used base plus a rotating private sheet. Whole-group reservation always
   fits, but doing so may thrash other idle, still-useful sources. */
static unsigned run(unsigned n,unsigned roomCap,unsigned subset,int shrink){
    enum { EN=6 };unsigned sz[EN]={0},age[EN]={0},stamp=0,written=0,used=0;
    assert(n>=2&&n<=EN);
    for(unsigned fr=0;fr<90;fr++){
        bool active[EN]={0};unsigned sel=fr%(n-1)+1;active[0]=active[sel]=true;
        TxMirror m[EN]={0};for(unsigned i=0;i<n;i++)m[i]=(TxMirror){sz[i]?sz[i]:512*K,active[i],sz[i]!=0};
        TxNeed req={0};assert(txpCheck(m,n,8*1024*K+roomCap-used,8*1024*K,roomCap,0,&req));
        unsigned need[EN]={0};for(unsigned i=0;i<n;i++)if(active[i]&&!sz[i])need[i]=512*K;
        unsigned pressure=txwPressureTarget(req.extraFree,req.extraCap),budget[EN]={0};
        if(shrink&&pressure){for(unsigned i=1;i<n;i++)if(need[i])budget[i]=txwSavings(512*K,subset);
          for(unsigned retry=0;retry<TXW_MAX_PROBES&&pressure;retry++){unsigned amount=0,id=txwPressureNext(budget,n,&amount);if(id==TXW_NO_SLOT)break;
            need[id]=subset;pressure=pressure>amount?pressure-amount:0;}}
        unsigned bytes=0;for(unsigned i=0;i<n;i++)bytes+=need[i];
        while(used+bytes>roomCap){unsigned v=TXW_NO_SLOT;
           for(unsigned i=0;i<n;i++)if(!active[i]&&sz[i]&&(v==TXW_NO_SLOT||age[i]<age[v]))v=i;
           assert(v!=TXW_NO_SLOT);used-=sz[v];sz[v]=0;}
        for(unsigned i=0;i<n;i++)if(active[i]){if(need[i]){used+=need[i];sz[i]=need[i];written+=need[i];}age[i]=++stamp;}
        assert(used<=roomCap&&sz[0]&&sz[sel]);
    }
    return written;
}
int main(void){
 assert(!txwPressureTarget(0,0)&&txwPressureTarget(0,4096)==4096&&txwPressureTarget(8192,4096)==8192);
 assert(txwSavings(512*K,64*K)==448*K && !txwSavings(16*K,8*K)&&!txwSavings(128*K,96*K));
 assert(!txwSavings(12345,2)&&!txwSavings(1024*K+4096,8*K)&&!txwSavings(128*K,0));
 unsigned s[]={32*K,256*K,256*K,0,96*K},amount=99;
 assert(txwPressureNext(s,5,&amount)==1&&amount==256*K);
 /* Largest is UV-rejected: it is not selected or treated as saved. */
 assert(txwPressureNext(s,5,&amount)==2&&amount==256*K);
 assert(txwPressureNext(s,5,&amount)==4&&amount==96*K);
 assert(txwPressureNext(s,5,&amount)==0&&amount==32*K);
 assert(txwPressureNext(s,5,&amount)==TXW_NO_SLOT&&amount==0);
 assert(txwPressureNext(NULL,5,&amount)==TXW_NO_SLOT&&txwPressureNext(s,129,&amount)==TXW_NO_SLOT);
 for(unsigned n=3;n<=6;n++)for(unsigned k=1;k<=3;k++){
    unsigned cap=(n-1)*512*K,sub=K*(1u<<(k+3));
    unsigned before=run(n,cap,sub,0),after=run(n,cap,sub,1);
    if(n>3) assert(after<before);
    assert(after<=before);printf("%u sheets cap=%u crop=%u base=%u policy=%u\n",n,cap,sub,before,after);
 }
 assert(run(5,5*512*K,64*K,0)==run(5,5*512*K,64*K,1));
 return 0;
}
