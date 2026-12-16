/* SPDX-License-Identifier: GPL-3.0-or-later
 * Untimed diagnostics only. Observe SDL's actual software window target
 * after the normal copy and before Present invalidates it. The source
 * texture and original displayed frame are never changed. No audio/input. */
#include <SDL.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern bool tmnxTileCaptureLatest(unsigned*,unsigned*,unsigned*,unsigned*);
enum { OUT_W=640, OUT_H=480, TOP_W=400, TOP_H=240, WORDS=19 };
static uint32_t rgba[OUT_W*OUT_H], hdr[WORDS];
static unsigned admitted;
static bool waiting, broken;

static void reject(unsigned stamp,const char *why){
    broken=true;waiting=false;
    fprintf(stderr,"TMHOWNER|fault|stamp=%u|reason=%s\n",stamp,why);
}
void tmhOwnerPrepare(SDL_Renderer *r,SDL_Texture *texture,unsigned srcW,unsigned srcH){
    unsigned stamp,role,part,render;
    if(broken||!tmnxTileCaptureLatest(&stamp,&role,&part,&render)||stamp==admitted)return;
    if(waiting||stamp!=admitted+1||!role||role>3||!part||part>4||!render){reject(stamp,"stamp");return;}
    SDL_RendererInfo info;
    SDL_Rect logical;
    SDL_BlendMode blend;
    int w=0,h=0,lw=0,lh=0; uint32_t fmt=0;
    SDL_RenderGetLogicalSize(r,&lw,&lh);
    SDL_RenderGetViewport(r,&logical);
    if(srcW!=TOP_W||srcH!=TOP_H||lw!=TOP_W||lh!=TOP_H||
       SDL_GetRenderTarget(r)!=NULL||SDL_GetRendererInfo(r,&info)||
       !(info.flags&SDL_RENDERER_SOFTWARE)||(info.flags&SDL_RENDERER_ACCELERATED)||
       SDL_GetRendererOutputSize(r,&w,&h)||w!=OUT_W||h!=OUT_H||
       SDL_QueryTexture(texture,&fmt,NULL,NULL,NULL)||fmt!=SDL_PIXELFORMAT_ABGR8888||
       SDL_GetTextureBlendMode(texture,&blend)||blend!=SDL_BLENDMODE_NONE||
       logical.x<0||logical.y<0||logical.w<1||logical.h<1){reject(stamp,"software-display-owner");return;}
    for(unsigned j=0;j<OUT_W*OUT_H;++j)rgba[j]=UINT32_C(0xd7d7d7d7);
    const SDL_Rect full={0,0,OUT_W,OUT_H};
    if(SDL_RenderReadPixels(r,&full,SDL_PIXELFORMAT_RGBA32,rgba,OUT_W*4)){
        reject(stamp,"read-software-target");return;
    }
    const uint32_t record[WORDS]={UINT32_C(0x31534f48),1,stamp,role,part,render,0,
        (uint32_t)w,(uint32_t)h,srcW,srcH,info.flags,fmt,(uint32_t)blend,
        (uint32_t)logical.x,(uint32_t)logical.y,(uint32_t)logical.w,(uint32_t)logical.h,sizeof rgba};
    memcpy(hdr,record,sizeof hdr);waiting=true;
}
void tmhOwnerCommit(unsigned present){
    if(!waiting||broken)return;
    waiting=false;hdr[6]=present;
    if(!present){reject(hdr[2],"present ordinal");return;}
    char file[64];
    int n=snprintf(file,sizeof file,"host-owner-%u%u.bin",hdr[3],hdr[4]);
    if(n<0||(size_t)n>=sizeof file){reject(hdr[2],"receipt name");return;}
    FILE *f=fopen(file,"wbx");
    if(!f){reject(hdr[2],"receipt open");return;}
    bool complete=fwrite(hdr,sizeof hdr,1,f)==1&&fwrite(rgba,sizeof rgba,1,f)==1;
    complete=(fclose(f)==0)&&complete;
    if(!complete){reject(hdr[2],"receipt close");return;}
    admitted=hdr[2];
    fprintf(stderr,"TMHOWNER|close|stamp=%u|role=%u|part=%u|render=%u|present=%u|owner=SDL_SOFTWARE_WINDOW|rgba_bytes=%u\n",
            hdr[2],hdr[3],hdr[4],hdr[5],hdr[6],hdr[18]);
}
