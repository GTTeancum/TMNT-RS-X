/* SPDX-License-Identifier: GPL-3.0-or-later
 * Synthetic host controls for the detached experimental window planner.
 * From the repository root:
 * cc -std=c11 -O2 xbox/experimental/texture-upload/test-two-window.c -lm -o /tmp/two-window-check
 * /tmp/two-window-check
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define TMNX_TD_VALIDATOR_ONLY
#include "../../render/sample.h"
#include "tile-upload.h"
#include "../renderer/code/render/window.h"
#include "two-window.h"

static TwScratch scratch;
static TwPlan out;
static unsigned cases, pixels;
#define check(e) do{assert(e);++cases;}while(0)

static TwDraw box(unsigned x,unsigned y,unsigned n,bool swap,bool reverse,unsigned w,unsigned h){
    float a=(float)x/w,b=(float)(x+n)/w,c=(float)y/h,d=(float)(y+n)/h;
    return (TwDraw){
        .area={x,x+n-1u,y,y+n-1u},
        .in=swap?(TwUV){c,d,reverse?b:a,reverse?a:b}:(TwUV){reverse?b:a,reverse?a:b,c,d},
        .nx=n,.ny=n,.swap=swap,.nearest=true,.palette=true,.admitted=true
    };
}
static unsigned indexAt(float a,float b,unsigned n,unsigned x,unsigned size){
    double u=(a+((double)b-a)*((x+0.5)/n))*size;
    return u<0?0:u>=size?size-1u:(unsigned)u;
}
static void compare(TwDraw d,unsigned i,unsigned w,unsigned h){
    const TxWindow q=out.q[out.plane[i]];
    const TwUV v=out.coordinates[i],u=d.in;
    for(unsigned y=0;y<d.ny;++y)for(unsigned x=0;x<d.nx;++x){
        const unsigned a=indexAt(u.ua,u.ub,d.nx,x,d.swap?h:w),b=indexAt(u.va,u.vb,d.ny,y,d.swap?w:h);
        const unsigned c=indexAt(v.ua,v.ub,d.nx,x,d.swap?q.h:q.w),e=indexAt(v.va,v.vb,d.ny,y,d.swap?q.w:q.h);
        assert(a==(d.swap?q.y:q.x)+c&&b==(d.swap?q.x:q.y)+e);
        ++pixels;
    }
}
int main(void){
    for(unsigned w=256;w<=1024;w*=2)for(unsigned h=256;h<=1024;h*=2)for(unsigned n=8;n<=32;n*=2){
        TwDraw d[]={box(0,0,n,false,false,w,h),box(w-n,h-n,n,true,true,w,h),
                    box(0,0,n,true,true,w,h),box(w-n,h-n,n,false,true,w,h)};
        const TxWindow old={0,0,w,h};
        check(twChoose(d,4,w,h,true,old,&scratch,&out)==TW_SPLIT);
        check(out.n==4&&out.plane[0]==out.plane[2]&&out.plane[1]==out.plane[3]&&out.plane[0]!=out.plane[1]);
        check(out.bytesBoth==8192&&out.bytesBoth+TW_MIN_SAVE<=out.bytesOld);
        for(unsigned i=0;i<4;++i)compare(d[i],i,w,h);
        TwPlan previous=out;

        d[1].nearest=false;
        check(twChoose(d,4,w,h,true,old,&scratch,&out)==TW_ORIGINAL);
        d[1].nearest=true;d[1].palette=false;
        check(twChoose(d,4,w,h,true,old,&scratch,&out)==TW_ORIGINAL);
        d[1].palette=true;d[1].admitted=false;
        check(twChoose(d,4,w,h,true,old,&scratch,&out)==TW_ORIGINAL);
        d[1].admitted=true;
        check(twChoose(d,4,w,h,false,old,&scratch,&out)==TW_ORIGINAL);
        TwQuota noSort={0,TW_SAMPLE_BUDGET},noSamples={TW_SORT_BUDGET,0};
        check(twChooseWithBudget(d,4,w,h,true,old,&scratch,&out,&noSort)==TW_ORIGINAL);
        check(twChooseWithBudget(d,4,w,h,true,old,&scratch,&out,&noSamples)==TW_ORIGINAL);
        check(!memcmp(&out,&previous,sizeof(out)));
    }
    const TxWindow full={0,0,1024,1024};
    TwDraw edge[2]={box(0,0,32,false,false,1024,1024),box(992,992,32,false,false,1024,1024)};
    edge[0].in.ua-=1.f/1024.f;edge[0].in.ub-=1.f/1024.f;edge[0].area.r=30;
    edge[1].in.ua+=1.f/1024.f;edge[1].in.ub+=1.f/1024.f;edge[1].area.l=993;
    check(twChoose(edge,2,1024,1024,true,full,&scratch,&out)==TW_SPLIT);
    compare(edge[0],0,1024,1024);compare(edge[1],1,1024,1024);
    check(twChoose(edge,TW_DRAWS+1u,1024,1024,true,full,&scratch,&out)==TW_REJECT);
    check(twChoose(edge,2,1024,1024,true,(TxWindow){1,0,1024,1024},&scratch,&out)==TW_REJECT);
    edge[0].in.ua=NAN;
    check(twChoose(edge,2,1024,1024,true,full,&scratch,&out)==TW_REJECT);
    printf("PASS %u synthetic controls and %u exact point comparisons\n",cases,pixels);
    return 0;
}
