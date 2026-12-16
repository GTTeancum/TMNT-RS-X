/* SPDX-License-Identifier: GPL-3.0-or-later
 * Standalone, synthetic device calibration only. No game, saved data,
 * controller, console file writer, or physical mode switch after init. */
#include <windows.h>
#include <xboxkrnl/xboxkrnl.h>
#include <hal/video.h>
#include <pbkit/pbkit.h>
#include <string.h>
#include <stdio.h>
#include "driver.h"
#include "whole-api.h"
#include "measured-profile.h"

enum { MIN_FREE=8u<<20, W=400,H=240, SENTINEL=0x593190 };
static uint32_t front;
static volatile uint32_t *rawC,*rawZ;
static uint32_t base[2][TMN_RAMP_WORDS],normal[2][TMN_RAMP_WORDS],
                decor[2][TMN_RAMP_WORDS],depth[2][TMN_RAMP_WORDS],depthAlt[TMN_RAMP_WORDS];
static uint32_t pal[1][256];
static uint32_t *seedTexture;
static uint8_t *rampTexture;
static unsigned cfail, zfail;
uint64_t svcGetSystemTick(void){LARGE_INTEGER t; QueryPerformanceCounter(&t);return (uint64_t)t.QuadPart;}
static uint32_t crtc(void){return VIDEOREG(0x00600800u)&0x03ffffffu;}
bool tmnxWholeCpuScanout(void){return front&&crtc()==front;}

static unsigned axis(unsigned v,unsigned y) {
    unsigned bit=1,o=0;
    for(unsigned k=1;k<TMN_RAMP_W;k<<=1){
        if(!y&&(v&k))o|=bit;bit<<=1;
        if(k<TMN_RAMP_H){if(y&&(v&k))o|=bit;bit<<=1;}
    }
    return o;
}
static bool draw(NvlQueued *q,unsigned n) {
    const NvlSeed clear={0xff19315bu,SENTINEL};unsigned page=0;uint64_t prep=0;
    return nvl_whole_run(q,n,(const uint32_t (*)[256])pal,1,&clear,&page,&prep)
        && page!=front && nvlOwnerPage(page) && crtc()==front;
}
static bool runRaster(TmnBlendRamp r,enum TmnBlendMode m,uint32_t *seedOut,uint32_t *color,uint32_t *zOut){
    for(unsigned y=0;y<TMN_RAMP_H;y++){
        uint32_t d=0;
        for(unsigned l=0;l<4;l++)d|=(uint32_t)tmnRampDest(r,l,y)<<(l*8u);
        for(unsigned x=0;x<TMN_RAMP_W;x++)seedTexture[y*TMN_RAMP_W+x]=d;
    }
    for(unsigned x=0;x<TMN_RAMP_W;x++){
        uint32_t c=0;
        for(unsigned l=0;l<4;l++)c|=(uint32_t)tmnRampSource(r,l,x)<<(l*8u);
        pal[0][x]=c;
    }
    /* Keep the full logical render pass and its physical page preparation
       identical to the adapter, but NEVER publish an optical calibration. */
    const Nv2Draw bg={.x1=256,.y1=128,.u1=256,.v1=128,.mask=NV2_MASK_C};
    const Nv2Draw fg={.x1=256,.y1=128,.u1=1,.v1=1,
                        .mask=NV2_MASK_C|(m==TMN_BLEND_PREMULT?8u:0u)};
    NvlQueued q[2]={
        {bg,256,128,NVL_PATCH_ARGB,seedTexture},
        {fg,256,128,NV2_P8,rampTexture}
    };
    if(!draw(q,1))return false;
    /* Raw reads after the existing wait, exclusively in this diagnostic. */
    for(unsigned y=0;y<TMN_RAMP_H;y++)for(unsigned x=0;x<TMN_RAMP_W;x++){
        unsigned i=y*TMN_RAMP_W+x, j=y*W+x;
        uint32_t c=rawC[j],z=rawZ[j];
        if(c!=seedTexture[i])cfail++;
        if(z>>8!=SENTINEL)zfail++;
        if(seedOut)seedOut[i]=c;
        zOut[i]=z;
    }
    if(cfail||zfail||!draw(q,2))return false;
    for(unsigned y=0;y<TMN_RAMP_H;y++)for(unsigned x=0;x<TMN_RAMP_W;x++){
        unsigned i=y*TMN_RAMP_W+x,j=y*W+x;
        color[i]=rawC[j];if(rawZ[j]!=zOut[i])zfail++;
    }
    return !zfail;
}
static unsigned rows;
static void writeMap(const TmnBlendMap *p){
    static const char hex[]="0123456789abcdef";
    if(!p->valid)return;
    for(unsigned lane=0;lane<3;lane++)for(unsigned k=0;k<16;k++){
        char s[49];s[48]=0;
        for(unsigned i=0;i<16;i++){
            unsigned v=p->rgb[lane][16u*k+i];
            if(v>255)v=256;
            s[i*3]=hex[v>>8];s[i*3+1]=hex[(v>>4)&15u];s[i*3+2]=hex[v&15u];
        }
        DbgPrint("TMNXBLEND|v1|row|mode=%u|alpha=%u|lane=%u|offset=%u|rgb=%s\n",
                p->mode,p->a,lane,k*16,s);rows++;
    }
}
static unsigned route(void){
    uint32_t *c=NULL,*z=NULL;unsigned bytes=0;
    front=crtc();
    if(!front||!nvl_drv_start(&c,&z,&bytes)||!tmnxWholeCpuScanout())return 2;
    rawC=c;rawZ=z;
    seedTexture=nvl_drv_memory(sizeof base[0],MIN_FREE);
    rampTexture=nvl_drv_memory(TMN_RAMP_WORDS,MIN_FREE);
    if(!seedTexture||!rampTexture||nvl_drv_room()<MIN_FREE)return 3;
    for(unsigned y=0;y<TMN_RAMP_H;y++)for(unsigned x=0;x<TMN_RAMP_W;x++)
        rampTexture[axis(x,0)|axis(y,1)]=(uint8_t)x;
    nvl_drv_before(NULL);
    DbgPrint("TMNXBLEND|v1|begin|cases=14|logical_bytes=%u|scratch=%u|free=%u\n",
             bytes,(unsigned)(sizeof base+sizeof normal+sizeof decor+sizeof depth+sizeof depthAlt+sizeof base[0]+TMN_RAMP_WORDS),nvl_drv_room());
    static const uint8_t alpha[]={1,127,128,143,199,246,254};
    unsigned cases=0,valid=0;
    for(unsigned m=0;m<2;m++)for(unsigned a=0;a<sizeof alpha;a++){
        TmnObservedBlend p={0};TmnBlendMap map={0};
        for(unsigned h=0;h<2;h++){
            const TmnBlendRamp r={alpha[a],h,0}, e={alpha[a],h,1};
            p.q[h]=r;
            if(!runRaster(r,m,base[h],normal[h],depth[h])||
               !runRaster(e,m,NULL,decor[h],depthAlt)||memcmp(depth[h],depthAlt,sizeof depthAlt)){
                DbgPrint("TMNXBLEND|v1|fault|mode=%u|alpha=%u|half=%u|seed_diff=%u|depth_diff=%u\n",
                         m,alpha[a],h,cfail,zfail);return 4;
            }
            p.seed[h]=base[h];p.normal[h]=normal[h];p.decorrelated[h]=decor[h];p.depth[h]=depth[h];
        }
        p.rawDepth=depth[0][0];
        TmnBlendProbeDiff d[2]={{0}};bool observed=true;
        for(unsigned h=0;h<2;h++)observed=observed&&tmnCheckRamp(p.q[h],m,p.seed[h],p.normal[h],p.decorrelated[h],p.depth[h],p.rawDepth,TMN_RAMP_WORDS,d+h);
        if(!observed)return 5;
        bool ok=tmnCalibrateMap(&p,m,&map);if(ok)valid++;
        unsigned fits[3]={0},corr[3]={0};
        if(ok)for(unsigned l=0;l<3;l++)for(unsigned k=0;k<256;k++){
            if(map.rgb[l][k]<256)fits[l]++;
            if(map.rgb[l][k]<256&&map.rgb[l][k]!=k)corr[l]++;
        }
        DbgPrint("TMNXBLEND|v1|case|mode=%u|alpha=%u|valid=%u|diff=%u,%u,%u,%u|cross=%u,%u,%u,%u|fit=%u,%u,%u|corrected=%u,%u,%u\n",
                 m,alpha[a],ok,d[0].mismatch[0]+d[1].mismatch[0],d[0].mismatch[1]+d[1].mismatch[1],d[0].mismatch[2]+d[1].mismatch[2],d[0].mismatch[3]+d[1].mismatch[3],
                 d[0].cross[0]+d[1].cross[0],d[0].cross[1]+d[1].cross[1],d[0].cross[2]+d[1].cross[2],d[0].cross[3]+d[1].cross[3],
                 fits[0],fits[1],fits[2],corr[0],corr[1],corr[2]);
        writeMap(&map);cases++;
    }
    DbgPrint("TMNXBLEND|v1|end|completed=%u|valid=%u|rows=%u|owner_unchanged=%u\n",cases,valid,rows,tmnxWholeCpuScanout());
    nvl_drv_free(seedTexture);nvl_drv_free(rampTexture);nvl_drv_close();return !tmnxWholeCpuScanout()?6:0;
}
int main(void){
    unsigned status=XVideoSetMode(640,480,32,REFRESH_DEFAULT)?route():1;
    DbgPrint("TMNXBLEND|v1|exit|status=%u\n",status);
    for(;;)Sleep(1000);
}
