/* SPDX-License-Identifier: GPL-3.0-or-later
 * Private opt-in original command replay. Not a game/release executable. */
#if !defined(TMNX_GPU_ONE_PENDING) || !defined(TMNX_PRIVATE_COMBAT_PROOF)
#error This diagnostic must never compile in an ordinary build
#endif
#include <windows.h>
#include <xboxkrnl/xboxkrnl.h>
#include <hal/video.h>
#include <pbkit/pbkit.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <zlib.h>
#include "driver.h"
#include "whole-api.h"
#include "retire-native.h"
#include "replay-wire.h"
#include "cpu-handoff.h"

typedef struct {PrTexture p;long pos;bool pinned;uint8_t*dst;} Texture;
static Texture fTex[PR_TEX], resident[PR_TEX];
static Nv2Draw drawSpec[PR_DRAWS];
static NvlQueued queued[PR_DRAWS];
static uint32_t palette[PR_PAL][256],expected[PR_PIXELS],expectedDepth[PR_PIXELS];
static _Alignas(64) uint8_t stage[PR_TEXTURE_MAX];
static uint32_t *rawC,*rawZ, cpuFront;
static unsigned held,ownerFlips,minFree=UINT32_MAX,faultRole,faultFrame;
static PrPair admittedPair;
static bool admissionBound;
static ProofCpuHandoff cpuHandoff;
uint64_t svcGetSystemTick(void){LARGE_INTEGER v;QueryPerformanceCounter(&v);return (uint64_t)v.QuadPart;}
static uint32_t owner(void){return VIDEOREG(0x00600800u)&0x03ffffffu;}
bool tmnxWholeVideoAvailable(void){return cpuFront!=0;}
bool tmnxWholeCpuScanout(void){
    /* Called by nvl_drv_close. Deliberately verify only: no already-owner
       fast path and no register write can authorize this teardown. */
    return proofCpuRelease(&cpuHandoff,owner());
}
static bool handoffGeometry(const volatile uint32_t **fb){
    const VIDEO_MODE mode=XVideoGetMode();
    const void *p=XVideoGetFB();
    if(!p||mode.width!=640||mode.height!=480||mode.bpp!=32||
       (MmGetPhysicalAddress((void *)p)&0x03ffffffu)!=cpuFront)return false;
    *fb=(const volatile uint32_t *)p;
    return true;
}
static unsigned cpuScanoutCrc(const volatile uint32_t *fb){
    uint8_t line[640*3];unsigned c=0;
    for(unsigned y=0;y<480;y++){
        for(unsigned x=0;x<640;x++){
            const uint32_t v=fb[y*640+x];
            line[x*3]=(uint8_t)(v>>16);line[x*3+1]=(uint8_t)(v>>8);line[x*3+2]=(uint8_t)v;
        }
        c=(unsigned)crc32(c,line,sizeof line);
    }
    return c;
}
static bool observeCpuHandoff(uint32_t old){
    const volatile uint32_t *fb=NULL;
    if(!handoffGeometry(&fb)||
       !proofCpuBegin(&cpuHandoff,old,cpuFront,owner(),
                      nvlAsyncMutationAllowed()&&!pb_busy()&&nvlOwnerPage(old)))return false;
    if(!nvlOffscreenVBlank()||owner()!=old)return proofCpuFail(&cpuHandoff);
    /* Sole HAL owner. Keep outgoing backed, even if this read returns the
       desired address ahead of PGRAPH/display having latched it. */
    VIDEOREG(0x00600800u)=cpuFront;
    if(!proofCpuSelect(&cpuHandoff,owner()))return false;
    const uint64_t selected=svcGetSystemTick();
    uint64_t edge[2]={0,0};
    for(unsigned i=0;i<2;i++){
        const bool later=nvlOffscreenVBlank();
        edge[i]=svcGetSystemTick();
        if(!proofCpuEdge(&cpuHandoff,owner(),later&&edge[i]>(i?edge[i-1]:selected)))return false;
    }
    if(!handoffGeometry(&fb))return proofCpuFail(&cpuHandoff);
    const unsigned expected=cpuScanoutCrc(fb);
    if(owner()!=cpuFront||pb_busy())return proofCpuFail(&cpuHandoff);
    DbgPrint("TMNXWHOLE|v1|cpu_ready|ticket=9|previous=%08x|owner=%08x|edges=2|edge1=%08x%08x|edge2=%08x%08x|w=640|h=480|pitch=2560|source=xrgb8888|crc=rgb24|optical=%08x\n",
             old,cpuFront,(unsigned)(edge[0]>>32),(unsigned)edge[0],(unsigned)(edge[1]>>32),(unsigned)edge[1],expected);
    Sleep(1400); /* independent external observer; old GPU page is still pinned */
    if(!handoffGeometry(&fb)||cpuScanoutCrc(fb)!=expected||pb_busy()||
       !proofCpuEnd(&cpuHandoff,owner(),true))return proofCpuFail(&cpuHandoff);
    DbgPrint("TMNXWHOLE|v1|cpu_end|ticket=9|previous=%08x|owner=%08x|edges=2|edge1=%08x%08x|edge2=%08x%08x|w=640|h=480|pitch=2560|source=xrgb8888|crc=rgb24|optical=%08x\n",
             old,cpuFront,(unsigned)(edge[0]>>32),(unsigned)edge[0],(unsigned)(edge[1]>>32),(unsigned)edge[1],expected);
    return true;
}
bool tmnxWholeFlip(uint32_t p){
    const uint32_t old=owner();
    if(!cpuFront||p==old||p==cpuFront||(p&4095u)||p>0x04000000u-640u*480u*4u||
       !nvlOwnerPage(p)||(old!=cpuFront&&!nvlOwnerPage(old))||!nvlOffscreenVBlank()||owner()!=old)return false;
    VIDEOREG(0x00600800u)=p;
    if(owner()!=p)return false;
    ++ownerFlips;return true;
}
static unsigned pages(unsigned n){return (n+4095u)&~4095u;}
static unsigned room(void){const unsigned p=nvl_drv_room();if(p<minFree)minFree=p;return p;}
static bool get(FILE*f,void*p,size_t n){return fread(p,1,n,f)==n;}
static unsigned digest(const void*p,unsigned n){return (unsigned)crc32(0,p,n);}
static bool dim(unsigned n){return n>=8&&n<=1024&&!(n&(n-1));}
static bool finiteUv(float u){return u>=-64.f&&u<=64.f;}
static bool validDraw(const Nv2Draw*d,unsigned np){
    return d->tex&&d->pal<PR_PAL&&!(d->mask&~15u)&&(d->mask&3u)&&d->aFunc<=2&&d->aRef<=255&&
           d->zFunc<=2&&d->z24<=0xffffffu&&d->x0>=0&&d->x1<=400&&d->x0<d->x1&&
           d->y0>=0&&d->y1<=240&&d->y0<d->y1&&d->pal<=(np?np-1:0)&&
           finiteUv(d->u0)&&finiteUv(d->u1)&&finiteUv(d->v0)&&finiteUv(d->v1);
}
static Texture* residentFind(unsigned id){
    for(unsigned i=0;i<PR_TEX;i++)if(resident[i].dst&&resident[i].p.id==id)return resident+i;
    return NULL;
}
static Texture* freeSlot(void){
    for(unsigned i=0;i<PR_TEX;i++)if(!resident[i].dst)return resident+i;
    return NULL;
}
static bool checkTex(const PrTexture*t){
    return t->id&&dim(t->w)&&dim(t->h)&&(t->fmt==NV2_P8||t->fmt==NV2_A8)&&
           t->bytes==t->w*t->h&&t->bytes<=PR_TEXTURE_MAX;
}
typedef struct {
    uint64_t intake,upload,submit,pack,retire,flip;
    unsigned payload,charged,selected,allocated,evicted,polls;
} PrMeasure;
static bool texturePlan(FILE *f,const PrFrame *h,long *expect,PrMeasure*m){
    const uint64_t begin=svcGetSystemTick();
    unsigned selected=0,need=0;
    if(!nvlAsyncMutationAllowed()||!get(f,drawSpec,h->draws*sizeof(Nv2Draw))||
       !get(f,palette,h->palettes*sizeof palette[0]))return false;
    for(unsigned i=0;i<h->draws;i++)if(!validDraw(drawSpec+i,h->palettes))return false;
    for(unsigned i=0;i<PR_TEX;i++)resident[i].pinned=false;
    for(unsigned i=0;i<h->textures;i++){
        Texture*p=fTex+i;*p=(Texture){0};
        if(!get(f,&p->p,sizeof p->p)||!checkTex(&p->p))return false;
        for(unsigned j=0;j<i;j++)if(fTex[j].p.id==p->p.id)return false;
        p->pos=ftell(f);if(p->pos<0||fseek(f,(long)p->p.bytes,SEEK_CUR))return false;
        selected+=pages(p->p.bytes);
        Texture*x=residentFind(p->p.id);
        if(x){
            if(memcmp(&x->p,&p->p,sizeof p->p))return false;
            p->dst=x->dst;x->pinned=true;
        }else need+=pages(p->p.bytes);
    }
    for(unsigned i=0;i<h->draws;i++){
        const Nv2Draw*d=drawSpec+i;bool found=false;
        for(unsigned j=0;j<h->textures;j++)if(fTex[j].p.id==d->tex){
            found=true;if(fTex[j].p.fmt==NV2_P8&&d->pal>=h->palettes)return false;
            if(fTex[j].p.fmt==NV2_A8&&((d->mask&1)||!(d->mask&2)))return false;
            break;
        }
        if(!found)return false;
    }
    *expect=ftell(f);if(*expect<0||selected>PR_CAP)return false;
    /* Single earlier lease is already verified retired + flipped. Old
       textures still referenced by the current frame remain pinned. Only
       idle mirrors can be released; no front/scaler/target pointer here. */
    if(!nvlAsyncMutationAllowed())return false;
    for(unsigned i=0;i<PR_TEX;i++)if(resident[i].dst&&!resident[i].pinned){
        const unsigned p=pages(resident[i].p.bytes);
        nvl_drv_free(resident[i].dst);resident[i]=(Texture){0};held-=p;m->evicted+=p;
    }
    if(room()<PR_FREE+need||held>PR_CAP-need||held+need!=selected)return false;
    /* Reserve all exact page requests before a single GPU-visible write. */
    for(unsigned i=0;i<h->textures;i++)if(!fTex[i].dst){
        Texture*x=fTex+i,*z=freeSlot();if(!z||!nvlAsyncMutationAllowed())return false;
        const unsigned n=pages(x->p.bytes);
        uint8_t*q=nvl_drv_memory(n,PR_FREE);
        if(!q||room()<PR_FREE)return false;
        x->dst=q;*z=*x;z->pinned=true;held+=n;m->allocated+=n;
    }
    if(held!=selected||room()<PR_FREE)return false;
    m->selected=selected;m->intake+=svcGetSystemTick()-begin;
    for(unsigned i=0;i<h->textures;i++){
        Texture*p=fTex+i;Texture*u=residentFind(p->p.id);
        if(!u||u->dst!=p->dst)return false;
        if(u->pos<0)continue; /* already committed earlier; trusted descriptor/CRC identity */
        uint64_t wall=svcGetSystemTick();
        if(fseek(f,p->pos,SEEK_SET)||!get(f,stage,p->p.bytes)||digest(stage,p->p.bytes)!=p->p.crc)return false;
        m->intake+=svcGetSystemTick()-wall;
        wall=svcGetSystemTick();
        if(!nvlAsyncMutationAllowed())return false;
        memcpy(p->dst,stage,p->p.bytes);
        nvl_drv_before(NULL);
        m->upload+=svcGetSystemTick()-wall;
        m->payload+=p->p.bytes;m->charged+=pages(p->p.bytes);
        u->pos=-1;
    }
    for(unsigned i=0;i<h->draws;i++){
        const Nv2Draw*d=drawSpec+i;Texture*t=residentFind(d->tex);
        if(!t||t->pos>=0)return false;
        queued[i]=(NvlQueued){*d,t->p.w,t->p.h,(uint8_t)t->p.fmt,t->dst};
    }
    return room()>=PR_FREE;
}
typedef struct {unsigned pixels,rmax,gmax,bmax,alpha,depth,rgbcrc,cpuCrc,gpuCrc,cpuZCrc,gpuZCrc;} PrCompare;
static PrCompare compare(unsigned tolerance){
    PrCompare d={0};uint8_t line[640*3];uint32_t *actual=(uint32_t*)stage,*actualZ=actual+PR_PIXELS;
    for(unsigned i=0;i<PR_PIXELS;i++){
        const uint32_t source=((volatile uint32_t*)rawC)[i];
        const uint32_t p=(source&0xff00ff00u)|((source>>16)&255u)|((source&255u)<<16);
        const uint32_t q=expected[i];actual[i]=p;
        unsigned distance[3];
        for(unsigned j=0;j<3;j++){unsigned a=(p>>(8*j))&255u,b=(q>>(8*j))&255u;distance[j]=a>b?a-b:b-a;}
        if(distance[0]>d.rmax)d.rmax=distance[0];
        if(distance[1]>d.gmax)d.gmax=distance[1];
        if(distance[2]>d.bmax)d.bmax=distance[2];
        d.pixels+=(distance[0]>tolerance||distance[1]>tolerance||distance[2]>tolerance);
        d.alpha+=(p>>24)!=(q>>24);
        actualZ[i]=((volatile uint32_t*)rawZ)[i]>>8;
        d.depth+=actualZ[i]!=expectedDepth[i];
    }
    d.cpuCrc=digest(expected,sizeof expected);d.gpuCrc=digest(actual,sizeof expected);
    d.cpuZCrc=digest(expectedDepth,sizeof expectedDepth);d.gpuZCrc=digest(actualZ,sizeof expectedDepth);
    for(unsigned y=0;y<480;y++){
        for(unsigned x=0;x<640;x++){
            uint32_t c=(y>=48&&y<432)?actual[((2*(y-48)+1)*240/768)*400+(2*x+1)*400/1280]:0;
            for(unsigned j=0;j<3;j++)line[x*3+j]=(uint8_t)(c>>(j*8));
        }
        d.rgbcrc=(unsigned)crc32(d.rgbcrc,line,sizeof line);
    }
    return d;
}
static int route(FILE*f,unsigned role,unsigned first){
    PrHeader hh;PrPair pair;
    if(!get(f,&hh,sizeof hh)||hh.magic!=PR_MAGIC||hh.version!=PR_VERSION||hh.frames!=PR_FRAMES||
       hh.role!=role||!get(f,&pair,sizeof pair))return 2;
    bool nonzero=false;for(unsigned i=0;i<sizeof pair.tag;i++)nonzero|=pair.tag[i]!=0;
    if(!nonzero||(admissionBound&&memcmp(&admittedPair,&pair,sizeof pair)))return 2;
    if(!admissionBound){admittedPair=pair;admissionBound=true;}
    for(unsigned i=0;i<PR_FRAMES;i++){
        PrFrame h;faultRole=role;faultFrame=first+i;
        if(!get(f,&h,sizeof h)||h.frame!=first+i||!h.textures||h.textures>PR_TEX||
           !h.draws||h.draws>PR_DRAWS||h.palettes>PR_PAL||h.d24!=0)return 3;
        long expectedAt;PrMeasure m={0};
        if(!texturePlan(f,&h,&expectedAt,&m))return 4;
        uint64_t clock=svcGetSystemTick();
        if(fseek(f,expectedAt,SEEK_SET)||!get(f,expected,sizeof expected)||
           !get(f,expectedDepth,sizeof expectedDepth)||digest(expected,sizeof expected)!=h.expected_crc||
           digest(expectedDepth,sizeof expectedDepth)!=h.expected_depth_crc)return 5;
        m.intake+=svcGetSystemTick()-clock;
        const uint32_t before=owner();const NvlSeed clear={h.argb,h.d24};
        clock=svcGetSystemTick();
        const uint64_t ticket=nvlAsyncSubmit(queued,h.draws,palette,h.palettes,&clear,&m.pack);
        m.submit=svcGetSystemTick()-clock; if(!ticket)return 6;
        /* No state mutation, uploading or CRTC operation while the ticket
           is in flight. Retirement is sampled from DMA+PGRAPH, not vblank. */
        clock=svcGetSystemTick();enum TmnNativePoll state;
        do{state=nvlAsyncPoll(ticket);m.polls++;if(state==TMN_NATIVE_BUSY)Sleep(0);}while(state==TMN_NATIVE_BUSY);
        m.retire=svcGetSystemTick()-clock;
        if(state!=TMN_NATIVE_READY||owner()!=before||room()<PR_FREE)return 7;
        /* Diagnostic only: genuine retirement already finished. No capture
           or proof sample work is counted in submit or retire. */
        PrCompare z=compare(role==2?1u:0u);
        DbgPrint("TMNXWHOLE|v1|logical|role=%u|frame=%u|ticket=%u|max=%u,%u,%u|out=%u|alpha=%u|d24=%u|cpu=%08x|gpu=%08x|cpu_z=%08x|gpu_z=%08x|optical=%08x\n",
                 role,h.frame,(unsigned)ticket,z.rmax,z.gmax,z.bmax,z.pixels,z.alpha,z.depth,z.cpuCrc,z.gpuCrc,z.cpuZCrc,z.gpuZCrc,z.rgbcrc);
        if(z.pixels||z.alpha||z.depth||owner()!=before)return 8;
        clock=svcGetSystemTick();
        if(!nvlAsyncFlip(ticket)||!nvlAsyncMutationAllowed())return 9;
        m.flip=svcGetSystemTick()-clock;
        if(room()<PR_FREE||owner()==before||!nvlOwnerPage(owner()))return 10;
        DbgPrint("TMNXWHOLE|v1|frame|role=%u|frame=%u|ticket=%u|before=%08x|owner=%08x|draws=%u|palettes=%u|textures=%u|selected=%u|allocated=%u|evicted=%u|payload=%u|charged=%u|free=%u|minfree=%u|intake=%u|upload=%u|submit=%u|pack=%u|retire=%u|flip=%u|polls=%u\n",
             role,h.frame,(unsigned)ticket,before,owner(),h.draws,h.palettes,h.textures,m.selected,m.allocated,m.evicted,m.payload,m.charged,room(),minFree,
             (unsigned)m.intake,(unsigned)m.upload,(unsigned)m.submit,(unsigned)m.pack,(unsigned)m.retire,(unsigned)m.flip,m.polls);
        const uint32_t shown=owner();
        /* The register readback proves requested ownership, not when the
           old scanout finishes. Wait one further genuine edge before the
           separate untimed observer aperture; observer still needs real,
           stable consecutive post-edge swaps. This is not charged as a GPU
           performance shortcut or a proof in place of the external display. */
        if(!nvlOffscreenVBlank()||owner()!=shown||!nvlAsyncMutationAllowed())return 20;
        DbgPrint("TMNXWHOLE|v1|ready|role=%u|frame=%u|ticket=%u|owner=%08x|optical=%08x\n",role,h.frame,(unsigned)ticket,shown,z.rgbcrc);
        Sleep(1400); /* untimed read-only independent optical window */
        if(owner()!=shown)return 11;
        DbgPrint("TMNXWHOLE|v1|end|role=%u|frame=%u|ticket=%u|owner=%08x|optical=%08x\n",role,h.frame,(unsigned)ticket,shown,z.rgbcrc);
    }
    return fgetc(f)!=EOF||ferror(f)?12:0;
}
static int run(void){
    unsigned iFree,n=0;cpuFront=owner();iFree=room();
    if(!cpuFront||cpuFront&4095u||iFree<PR_FREE||!nvl_drv_start(&rawC,&rawZ,&n)||
       !rawC||!rawZ||room()<PR_FREE||!nvlAsyncBegin(cpuFront))return 1;
    LARGE_INTEGER v;QueryPerformanceFrequency(&v);
    DbgPrint("TMNXWHOLE|v1|boot|orig=%08x|logical=%u|before=%u|free=%u|hz=%u|budget=%u|reserve=%u\n",
             cpuFront,n,iFree,room(),(unsigned)v.QuadPart,PR_CAP,PR_FREE);
    static const char *names[]={"D:\\PROOF2.PRG","D:\\PROOF3.PRG"};
    static const unsigned roles[]={2,3},first[]={12331,12082};
    for(unsigned i=0;i<2;i++){
        FILE*f=fopen(names[i],"rb");if(!f)return 13;
        int rc=route(f,roles[i],first[i]);
        if(fclose(f)||rc)return rc?rc:14;
    }
    if(ownerFlips!=8||!nvlAsyncMutationAllowed()||!nvlOwnerPage(owner())||pb_busy())return 15;
    const unsigned gpuFront=owner(),debt=held,beforeRestore=room();
    /* At this point every proof bracket ended and the only pending ticket
       retired before its own successful flip. CPU handback is the sole HAL
       edge; any unexpected observer/owner conservatively retains resources. */
    if(!observeCpuHandoff(gpuFront)||!tmnxWholeCpuScanout()||owner()!=cpuFront||!nvlAsyncObserveCpu(gpuFront)||
       !nvlAsyncMutationAllowed()||pb_busy()){
        DbgPrint("TMNXWHOLE|v1|cpu_fault|previous=%08x|owner=%08x|edges=%u|phase=%u|mirror_held=%u\n",
                 gpuFront,owner(),cpuHandoff.laterEdges,cpuHandoff.phase,held);
        return 17;
    }
    for(unsigned j=0;j<PR_TEX;j++)if(resident[j].dst){
        nvl_drv_free(resident[j].dst);held-=pages(resident[j].p.bytes);
        resident[j]=(Texture){0};
    }
    if(held||owner()!=cpuFront||room()<PR_FREE)return 18;
    const unsigned afterTextures=room();
    nvl_drv_close();
    if(owner()!=cpuFront||nvlOwnerPage(gpuFront)||room()<PR_FREE)return 19;
    DbgPrint("TMNXWHOLE|v1|close|flips=%u|pending=0|previous=%08x|restored=%08x|expected=%08x|mirror_debt=%u|mirror_held=0|before=%u|after_textures=%u|after=%u|private_retained=0\n",
             ownerFlips,gpuFront,owner(),cpuFront,debt,beforeRestore,afterTextures,room());
    return 0;
}
int main(void){
    const int ec=XVideoSetMode(640,480,32,REFRESH_DEFAULT)?run():16;
    DbgPrint("TMNXWHOLE|v1|exit|status=%u|role=%u|frame=%u|flips=%u|owner=%08x|minfree=%u\n",
             ec,faultRole,faultFrame,ownerFlips,owner(),minFree);
    /* Hold the observed front or quarantine ambiguous in-flight resources.
       The runner owns teardown. Never deallocate a potentially active page. */
    for(;;)Sleep(1000);
}
