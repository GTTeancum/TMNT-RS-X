/* SPDX-License-Identifier: MIT */
/* Host fixture for the actual staged HAL timing selector and kernel call. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../render/presenter.h"
#include "../render/video-mode.h"

static DWORD mock_encoder,captured_mode,captured_format,captured_pitch;
static unsigned steps;
static uint32_t surface[TMNX_OUT_W*TMNX_OUT_H];
static unsigned char *framebufferMemory,*_fb;
static DWORD dwEncoderSettings;
static VIDEO_MODE vmCurrent;

static void AvSendTVEncoderOption(PVOID base,ULONG op,ULONG param,ULONG *result)
{
    assert((uintptr_t)base==VIDEO_BASE && op==VIDEO_ENC_GET_SETTINGS && !param);
    *result=mock_encoder;
}
static void *AvGetSavedDataAddress(void){return NULL;}
static SIZE_T MmQueryAllocationSize(PVOID p){(void)p;assert(false);return 0;}
static void MmPersistContiguousMemory(PVOID p,SIZE_T n,BOOL persist)
{(void)p;(void)n;(void)persist;assert(false);}
static void AvSetSavedDataAddress(PVOID p){(void)p;assert(false);}
static void MmFreeContiguousMemory(PVOID p){assert(p==(void*)surface);}
static void *MmAllocateContiguousMemoryEx(SIZE_T size,ULONG lo,ULONG hi,ULONG align,ULONG prot)
{
    assert(size<=sizeof surface && !lo && hi==0x02ffffffu && align==0x1000
           && prot==(PAGE_READWRITE|PAGE_WRITECOMBINE));
    return surface;
}
static ULONG AvSetDisplayMode(PVOID base,ULONG step,ULONG mode,ULONG format,ULONG pitch,ULONG fb)
{
    assert((uintptr_t)base==VIDEO_BASE && step==steps);
    assert(fb==((uint32_t)(uintptr_t)surface & 0x7fffffffu));
    if(step) assert(captured_mode==mode && captured_format==format && captured_pitch==pitch);
    captured_mode=mode;captured_format=format;captured_pitch=pitch;
    return ++steps==1;
}
void XVideoSetVideoEnable(BOOL enabled){(void)enabled;}
void XVideoSetFlickerFilter(int level){(void)level;}
void XVideoSetSoftenFilter(BOOL enabled){(void)enabled;}
void XVideoSetGammaRamp(unsigned start,const GAMMA_RAMP_ENTRY *entries,unsigned count)
{(void)start;(void)entries;(void)count;}

/* The compiled include is cut at function boundaries from the stage script's
   pinned output; neither the mode table nor XVideoInit is mocked. */
/* The pinned SDK has an unused local in XVideoListModes. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "video-under-test.inc"
#pragma GCC diagnostic pop

typedef struct {const char *name;DWORD settings,mode;int refresh;bool wide;} Case;

int main(void)
{
    const DWORD ntsc=0x100, ntscj=0x200, pal=0x300;
    const Case cases[]={
        {"NTSC composite 480i",ntsc|AV_PACK_STANDARD|VIDEO_MODE_480P|VIDEO_MODE_720P,0x04010101,60,false},
        {"NTSC component 480i",ntsc|AV_PACK_HDTV|VIDEO_MODE_720P,0x0801010d,60,false},
        {"NTSC component 480i wide",ntsc|AV_PACK_HDTV|VIDEO_WIDESCREEN,0x0801010d,60,true},
        {"NTSC component 480p",ntsc|AV_PACK_HDTV|VIDEO_MODE_480P|VIDEO_MODE_720P,0x88070701,60,false},
        {"NTSC component 480p wide",ntsc|AV_PACK_HDTV|VIDEO_MODE_480P|VIDEO_WIDESCREEN,0x88070701,60,true},
        {"NTSC-J component 480p wide",ntscj|AV_PACK_HDTV|VIDEO_MODE_480P|VIDEO_WIDESCREEN,0x88070701,60,true},
        {"PAL-50 SCART",pal|AV_PACK_SCART|VIDEO_MODE_480P,0x60030307,50,false},
        {"PAL-60 component",pal|AV_PACK_HDTV|VIDEO_MODE_480P|VIDEO_60Hz,0x08010119,60,false},
        {"NTSC VGA square pixels",ntsc|AV_PACK_VGA|VIDEO_WIDESCREEN,0xc0060601,60,false},
        {"Conflicting wide/letterbox flags",ntsc|AV_PACK_HDTV|VIDEO_MODE_480P|VIDEO_WIDESCREEN|VIDEO_LETTERBOX,0x88070701,60,false},
        {"Unknown AV pack",ntsc|0xf0|VIDEO_WIDESCREEN,0,0,false},
        {"No encoder settings",0,0,0,false},
    };
    for(unsigned i=0;i<sizeof cases/sizeof cases[0];i++){
        const Case *c=&cases[i];
        mock_encoder=c->settings;dwEncoderSettings=0;steps=0;
        captured_mode=captured_format=captured_pitch=0;
        assert(!!XVideoSetMode(TMNX_OUT_W,TMNX_OUT_H,32,REFRESH_DEFAULT)==!!c->mode);
        assert(tmnxVideoActiveModeWord()==c->mode);
        assert(steps==(c->mode?2u:0u) && captured_mode==c->mode);
        assert(tmnxVideoWidescreen(XVideoGetEncoderSettings(),tmnxVideoActiveModeWord())==c->wide);
        VIDEO_MODE m=XVideoGetMode();
        if(c->mode){
            assert(m.width==640 && m.height==480 && m.bpp==32 && m.refresh==c->refresh);
            assert(captured_pitch==2560 && captured_format==VIDEO_A8R8G8B8);
        }else{
            assert(!m.width && !m.height && !m.bpp && !m.refresh);
        }
        printf("PASS %-31s encoder=%08x mode=%08x refresh=%d aspect=%s\n",
               c->name,c->settings,captured_mode,m.refresh,c->wide?"16:9":"4:3");
    }
    assert(!tmnxVideoWidescreen(ntsc|AV_PACK_HDTV|VIDEO_WIDESCREEN,0));
    return 0;
}
