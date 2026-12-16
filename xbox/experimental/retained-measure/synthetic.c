/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _POSIX_C_SOURCE 200809L
#define TMNX_HOST_RETAINED_BENCH
#include "retained.h"
#include <assert.h>
#include <stdio.h>
#include <time.h>

static MRetained retain;
static MPlanes control;
static MPage pages[2];
static uint32_t rgb[2][640*480],expected[640*480];
static MDraw lists[8][22];
static const MSeed seed={0xde34a509u,2};
static uint64_t timer(void){
    struct timespec t;assert(!clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t));
    return UINT64_C(1000000000)*t.tv_sec+t.tv_nsec;
}
typedef struct {const MDraw*ops;unsigned fail;} State;
static bool material(void*ctx,unsigned j,MRect b,MPlanes*p,uint32_t*maximum,unsigned*k,unsigned*sp){
    State *s=ctx;if(j==s->fail)return false;
    MDraw d=s->ops[j]; b=mIntersect(b,d.rect);
    *k=*sp=0; /* No claiming synthetic drawing is native packed L8. */
    unsigned sig=(unsigned)d.identity;
    for(unsigned y=b.y0;y<b.y1;y++)for(unsigned x=b.x0;x<b.x1;x++){
        unsigned i=y*M_W+x;
        uint32_t z=(sig+j*7u+(x^y)%5u)&31u;
        if(z<=p->d24[i]||(!((x+5u*y+sig)&7u)&&j%3u))continue;
        uint32_t op=(sig*UINT32_C(14326507)+x*5u+y*17u),a=(sig*13u+x-y)&255u;
        uint32_t out=0;
        for(unsigned c=0;c<4;c++){
            unsigned v=(op>>(c*8u))&255u,u=(p->rgba[i]>>(c*8u))&255u;
            out|=((v*a+u*(255u-a)+127u)/255u)<<(c*8u);
        }
        p->rgba[i]=out;if(j%4u!=2){p->d24[i]=z;if(maximum&&z>*maximum)*maximum=z;}
    }
    return true;
}
static void oracle(State*s,MLayout l,unsigned n){
    unsigned unused1,unused2;
    mClear(&control,seed,(MRect){0,0,M_W,M_H});
    for(unsigned i=0;i<n;i++)assert(material(s,i,(MRect){0,0,M_W,M_H},&control,NULL,&unused1,&unused2));
    /* Deliberately independent float-free slow formula over the whole page. */
    for(unsigned y=0;y<l.h;y++)for(unsigned x=0;x<l.w;x++){
        uint32_t p=0xff000000u;
        if(x>=l.x&&x<l.x+l.vieww&&y>=l.y&&y<l.y+l.viewh){
            unsigned ix=((2u*(x-l.x)+1u)*400u)/(2u*l.vieww);
            unsigned iy=((2u*(y-l.y)+1u)*240u)/(2u*l.viewh);
            uint32_t s=control.rgba[iy*400u+ix];
            p=0xff000000u|((s&255u)<<16)|(s&65280u)|((s>>16)&255u);
        }
        expected[y*l.pitch+x]=p;
    }
}
static void inputs(void){
    for(unsigned f=0;f<8;f++)for(unsigned j=0;j<22;j++){
        unsigned x=j<=2?0:(j*37u)%360u,y=j<=2?0:(j*19u)%215u;
        unsigned move=j>2&&j%2==1?f*3u:0;
        unsigned end=j<=2?400:mMin(x+move+31u+((j*11u)%143u),400u);
        unsigned endY=j<=2?240:mMin(y+24u+((j*23u)%73u),240u);
        lists[f][j]=(MDraw){{x+move,y,end,endY},j*9u+1u+(move?f*201u:0)};
    }
}
int main(void){
    inputs();MLayout l={1,1,640,640,480,0,48,640,384};
    assert(mGrid(&retain,25,15));
    unsigned didReuse=0,didRetain=0,didRebuild=0;MSample m={0};
    for(unsigned f=0;f<24;f++){
        unsigned q=f&1;
        l.surfaceLife=q+1;l.sampleLife=f>=12?2:1; l.x=f>=12?7:0;l.vieww=f>=12?626:640;
        if(f==12||f==17){bool same=f==17;l.surfaceLife+=2u;
            memset(rgb[q],0x96,sizeof rgb[q]);if(same)l.sampleLife=3;
        }
        State s={lists[f<8?f:f<16?7u:(f%7u)],UINT32_MAX};
        if(f==18){
            MSeed poison=seed;poison.rgba++;
            s.fail=1;
            assert(!mRetain(&retain,poison,s.ops,22,material,&s,timer,&m));
            assert(!mPresent(pages+q,rgb[q],640u*480u,l,&retain,false,timer,&m));
            s.fail=UINT32_MAX;
        }
        if(f==20)assert(mGrid(&retain,16,16));
        MSample frame={0};
        assert(mRetain(&retain,seed,s.ops,22,material,&s,timer,&frame));
        assert(mPresent(pages+q,rgb[q],640u*480u,l,&retain,false,timer,&frame));
        oracle(&s,l,22);
        assert(!memcmp(rgb[q],expected,sizeof expected));
        assert(!memcmp(&retain.pixels,&control,sizeof control));
        didReuse+=frame.reuse;didRetain+=frame.retained;didRebuild+=frame.rebuild;
        printf("%u %u %u %u %u %u %llu %llu %llu %llu %llu\n",f,frame.reuse,frame.retained,frame.rebuild,frame.passes,
               frame.scan_pixels,(unsigned long long)frame.pixels_full,(unsigned long long)frame.pixels_suffix,
               (unsigned long long)frame.plan_ns,(unsigned long long)frame.paint_ns,(unsigned long long)frame.scan_ns);
    }
    assert(didReuse&&didRetain&&didRebuild);
    static MDraw tooMany[8193];
    assert(!mRetain(&retain,seed,tooMany,8193,material,NULL,timer,&m));
    assert(!retain.valid);
    MDraw overflow[120];for(unsigned i=0;i<120;i++)overflow[i]=(MDraw){{0,0,400,240},i+1u};
    assert(!mRetain(&retain,seed,overflow,120,material,NULL,timer,&m));
    assert(!retain.valid);
    State s={lists[0],UINT32_MAX};
    assert(mRetain(&retain,seed,s.ops,22,material,&s,timer,&m));
    l.h=0;assert(!mPresent(pages,rgb[0],640u*480u,l,&retain,false,timer,&m));
    assert(!pages[0].valid);
    printf("all 24 independent color+depth+640x480 alternating-page checks; private retained bytes: %zu\n",sizeof retain);
    return 0;
}
