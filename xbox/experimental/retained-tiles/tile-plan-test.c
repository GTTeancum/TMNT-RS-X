/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "retained-plan.h"
#include <assert.h>
#include <stdio.h>
static TtFrame a,b;
int main(void){
    TtContributor seq[]={{0,0,400,240,1},{24,14,25,15,2},{200,90,225,105,3}};
    assert(ttCollect(&a,seq,3,64));assert(ttCollect(&b,seq,3,64));
    assert(ttPlan(&a,&b,0,true,true,1).work==TT_REUSE);
    seq[1].x1=26;seq[1].y1=16;seq[1].id=4;
    assert(ttCollect(&b,seq,3,64));
    assert(ttPlan(&a,&b,0,true,true,1).work==TT_FROM_PREFIX);
    assert(ttPlan(&a,&b,0,true,true,2).work==TT_FROM_SEED);
    assert(ttPlan(&a,&b,1,true,true,1).work==TT_FROM_PREFIX);
    assert(ttPlan(&a,&b,22,true,true,1).work==TT_REUSE);
    assert(ttCollect(&b,seq,1,65));assert(ttPlan(&a,&b,22,true,true,1).work==TT_FROM_SEED);
    seq[1].x1=401;assert(!ttCollect(&b,seq,3,64)&&!b.seed);
    assert(ttPlan(&a,&b,0,true,true,1).work==TT_BUST);
    TtLayout x={.bufferLife=1,.sampleLife=10,.pitch=2560,.x=0,.y=48,.w=640,.h=480,.cw=640,.ch=384,.format=32};
    TtLayout y=x;y.bufferLife=2;
    TtPage front={0},back={0};uint64_t g[TT_COUNT];
    for(unsigned i=0;i<TT_COUNT;i++)g[i]=80+i;
    assert(ttDirtyPage(&front,&x,0,g[0])&&ttDirtyPage(&back,&y,0,g[0]));
    assert(ttSealPage(&front,&x,g,true)&&ttSealPage(&back,&y,g,true));
    g[17]=1000;
    assert(ttDirtyPage(&front,&x,17,g[17])&&ttDirtyPage(&back,&y,17,g[17]));
    assert(ttSealPage(&back,&y,g,true)&&ttDirtyPage(&front,&x,17,g[17]));
    assert(!ttDirtyPage(&back,&y,17,g[17])&&!ttDirtyPage(&front,&x,18,g[18]));
    y.y=32;assert(ttDirtyPage(&back,&y,17,g[17]));y.y=48;y.sampleLife++;
    assert(ttDirtyPage(&back,&y,17,g[17]));y.sampleLife--;
    assert(!ttSealPage(&back,&y,g,false)&&ttDirtyPage(&back,&y,17,g[17]));
    puts("Earliest changed ordered contributor, old-front exclusion, rollback, origin/scale/page generations, clipped tiles checked");
}
