/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "phase-clock.h"
#include "phase-generation.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static TpLedger l;
static TpDevice d;
static const uint32_t pages[3]={0x300000,0x500000,0x700000};
static const TpAnchor a={32,100000,0x700000,0xfffffffdu,19,1};

static TpSample row(unsigned i,unsigned flags,TpMarks*m){
    bool gpu=(flags&TP_GPU)!=0;
    uint64_t start=a.commit+(uint64_t)i*10000u;
    *m=(TpMarks){0};
    if(gpu){
        for(unsigned n=0;n<TP_CLOCKS;n++)tp_mark(m,n,start+100+n*100);
        tp_put(m,l.last_ticket+1u,0x14000,0xc400);
    }
    return (TpSample){.present=a.present+i+1u,.commit=start+10000u,.owner=pages[i%3],
        .edge=a.edge+i+1u,.ticket=m->ticket,.backend=m->ticket,.flags=flags,.arm=(flags&TP_PROOF)?2u:0u};
}
static bool start(void){
    l.state=0;
    return tp_begin(&l,a,1000000);
}
static void controls(void){
    TpMarks m;
    for(unsigned j=0;j<16;j++){
        assert(start());
        TpSample r=row(0,TP_GPU,&m);
        switch(j){
        case 0:r.commit=a.commit;break;
        case 1:r.edge=a.edge;break;
        case 2:r.edge=a.edge+0x80000000u;break;
        case 3:r.present++;break;
        case 4:r.owner=a.owner;break;
        case 5:r.owner++;break;
        case 6:r.backend++;break;
        case 7:r.flags|=TP_DISCARDED;break;
        case 8:m.q[TP_READY]=0;break;
        case 9:m.q[TP_READY]=m.q[TP_POLL]-1;break;
        case 10:m.ticket++;break;
        case 11:m.bad=true;break;
        case 12:r.flags=TP_GPU|TP_CPU;break;
        case 13:r.flags=TP_CPU;break;
        case 14:r.ticket++;break;
        default:l.last_ticket=UINT32_MAX;break;
        }
        assert(!tp_observe(&l,&m,r)&&l.state==TP_INVALID&&!l.count);
    }
    assert(start());
    for(unsigned j=0;j<TP_MAX;j++){
        TpSample r=row(j,TP_GPU,&m);
        assert(tp_observe(&l,&m,r));
    }
    TpSample r=row(TP_MAX,TP_GPU,&m);
    assert(!tp_observe(&l,&m,r)&&l.count==TP_MAX&&l.state==TP_INVALID&&l.samples[0].present==33);
    assert(start());r=row(0,TP_GPU,&m);
    tp_mark(&m,TP_IN,UINT64_C(100001));
    assert(!tp_observe(&l,&m,r)&&m.bad);
    assert(start());
    for(unsigned i=0;i<3;i++){
        const unsigned flags=i==1?(TP_CPU|TP_DISCARDED):i==2?(TP_GPU|TP_PROOF):TP_GPU;
        r=row(i,flags,&m);
        if(i==1){
            r.ticket=l.last_ticket+1u;
            tp_mark(&m,TP_IN,r.commit-8000);
            tp_mark(&m,TP_OUT,r.commit-7000);
        }
        assert(tp_observe(&l,&m,r));
        if(i==1)assert(l.samples[1].ticket==21&&!l.samples[1].backend&&!l.samples[1].offset);
    }
    assert(l.samples[2].ticket==22&&l.samples[2].edge==0u);
    assert(!tp_seal(&l,(TpAnchor){r.present,r.commit,r.owner,r.edge,r.ticket,r.arm+1u}));
    assert(l.state==TP_INVALID);
    assert(start());
    r=row(0,TP_GPU,&m);assert(tp_observe(&l,&m,r));
    r=row(1,TP_CPU,&m);assert(tp_observe(&l,&m,r));
    r=row(2,TP_GPU|TP_PROOF,&m);
    assert(tp_observe(&l,&m,r)&&tp_seal(&l,(TpAnchor){r.present,r.commit,r.owner,r.edge,r.ticket,r.arm}));
    assert(!tp_observe(&l,&m,r)&&!tp_begin(&l,a,1000000)&&!tp_seal(&l,a));
    for(unsigned i=0;i<2;i++)assert(tp_device(&d.terminal,40u+i,0x14000,20u+i));
    for(unsigned i=0;i<TP_HOST_MAX;i++)assert(tp_device(&d.put,50u+i,0,0xc400));
    assert(!tp_device(&d.put,51u+TP_HOST_MAX,0,0xc400)&&d.put.bad);
    d.put=(TpDeviceLane){0};
    assert(tp_device(&d.put,11,0,0xc400)&&!tp_device(&d.put,10,0,0xc400)&&d.put.bad);
    d.put=(TpDeviceLane){0};
    assert(tp_device(&d.put,38,0,0xc400)&&tp_device(&d.put,42,0,0xc400));
}
static uint8_t data[TP_HEAD_BYTES+TP_MAX*TP_ROW_BYTES];
static size_t used,writes,max_write;
static bool collect(void*ctx,const uint8_t*b,size_t n){
    (void)ctx;
    assert(n<=sizeof(data)-used);
    memcpy(data+used,b,n);used+=n;++writes;if(n>max_write)max_write=n;
    return true;
}
static void generation_controls(void){
    const uint64_t a0=tp_generation(1,pages[0]), a1=tp_generation(2,pages[0]), b=tp_generation(3,pages[1]);
    assert(a0 && a1 && b && a0!=a1);
    assert(tp_selected(a0,a0,pages[0])==a0);
    assert(tp_selected(a0,a1,pages[0])==0 && tp_selected(a1,b,pages[1])==0);
    assert(tp_selected(a0,TP_GENERATION_BUSY,pages[0])==0);
    assert(tp_selected(a1,a1,pages[1])==0);
    assert(tp_generation(TP_HOST_MAX+1u,pages[0])==0&&tp_generation(0,pages[0])==0);
    static TpDeviceLane l;
    assert(tp_swap(&l,10,a0,TP_SOURCE_GL) && l.events[0].a==((1u<<30)|1u) && l.events[0].b==pages[0]);
    assert(tp_swap(&l,11,b,TP_SOURCE_UNKNOWN)&&!l.events[1].a&&!l.events[1].b);
    assert(tp_swap(&l,12,b|TP_GENERATION_BUSY,TP_SOURCE_GL)&&!l.events[2].a&&!l.events[2].b);
    assert(tp_swap(&l,13,b,TP_SOURCE_VGA) && l.events[3].a==((2u<<30)|3u) && l.events[3].b==pages[1]);
}
static void emit(const char*name){
    if(name){
        FILE *f=fopen(name,"wb");assert(f&&fwrite(data,1,used,f)==used&&!fclose(f));
    }
    used=0;
}
int main(int argc,char**argv){
    assert(argc==1||argc==3);
    controls();generation_controls();
    assert(tp_emit(&l,collect,NULL) && used==TP_HEAD_BYTES+3u*TP_ROW_BYTES &&
           !memcmp(data,"TMNPHAS1",8)&&writes==4&&max_write==TP_ROW_BYTES);
    emit(argc==3?argv[1]:NULL);
    assert(tp_device_output(&d,collect,NULL) && used==TP_HOST_HEAD_BYTES+4u*TP_HOST_ROW_BYTES &&
           !memcmp(data,"TMNDEV1\0",8));
    emit(argc==3?argv[2]:NULL);
    printf("guest ledger %zu bytes; guest mark scratch %zu; device lanes %zu; C controls: pass\n",
           sizeof(l),sizeof(TpMarks),sizeof(d));
}
