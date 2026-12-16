/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <SDL.h>
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
extern void tmhOwnerPrepare(SDL_Renderer*,SDL_Texture*,unsigned,unsigned);
extern void tmhOwnerCommit(unsigned);
static unsigned token=1;
bool tmnxTileCaptureLatest(unsigned*s,unsigned*r,unsigned*p,unsigned*n){*s=token;*r=1;*p=token;*n=100+token;return true;}
int main(void){
    assert(!SDL_Init(SDL_INIT_VIDEO));
    assert(SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"nearest"));
    SDL_Window *w=SDL_CreateWindow("test owner",0,0,640,480,0); assert(w);
    SDL_Renderer *r=SDL_CreateRenderer(w,-1,SDL_RENDERER_SOFTWARE);assert(r);
    assert(!SDL_RenderSetLogicalSize(r,400,240));
    SDL_Texture *t=SDL_CreateTexture(r,SDL_PIXELFORMAT_ABGR8888,SDL_TEXTUREACCESS_STREAMING,400,240);assert(t);
    static uint32_t pixels[400*240];
    for(unsigned y=0;y<240;++y)for(unsigned x=0;x<400;++x)
        pixels[y*400+x]=(x%253+1)|((y+1)<<8)|((1+(x*13+y*7)%251)<<16)|((x+y)%255<<24);
    assert(!SDL_UpdateTexture(t,NULL,pixels,400*4));
    assert(!SDL_SetRenderDrawColor(r,0,0,0,255));assert(!SDL_RenderClear(r));
    assert(!SDL_RenderCopy(r,t,NULL,NULL));
    tmhOwnerPrepare(r,t,400,240); SDL_RenderPresent(r);tmhOwnerCommit(11);
    FILE *f=fopen("host-owner-11.bin","rb");assert(f);
    uint32_t hdr[19];assert(fread(hdr,sizeof hdr,1,f)==1);
    assert(hdr[0]==0x31534f48&&hdr[2]==1&&hdr[5]==101&&hdr[6]==11&&hdr[7]==640&&hdr[8]==480);
    assert(hdr[11]&SDL_RENDERER_SOFTWARE);
    static uint32_t out[640*480]; assert(fread(out,sizeof out,1,f)==1&&fgetc(f)==EOF);fclose(f);
    unsigned halfup_diff=0, floor_diff=0, bars_sentinel=0, bars_black=0, bars_other=0, nonopaque=0;
    for(unsigned y=0;y<480;++y)for(unsigned x=0;x<640;++x){
        uint32_t p=out[y*640+x];
        if(y<48||y>=432){if(p==0xd7d7d7d7u)++bars_sentinel;else if(p==0xff000000u)++bars_black;else ++bars_other;continue;}
        const unsigned sy=y-48;
        uint32_t a=pixels[((2*sy+1)*240/768)*400+((2*x+1)*400/1280)];
        uint32_t b=pixels[(sy*240/384)*400+(x*400/640)];
        halfup_diff+=((a^p)&0xffffffu)!=0;floor_diff+=((b^p)&0xffffffu)!=0;nonopaque+=(p>>24)!=255;
    }
    fprintf(stderr,"Fixture actual target: viewport=%u,%u,%u,%u half-centred mistakes=%u scaled-floor mistakes=%u bars black=%u untouched=%u other=%u nonopaque=%u\n",
            hdr[14],hdr[15],hdr[16],hdr[17],halfup_diff,floor_diff,bars_black,bars_sentinel,bars_other,nonopaque);
    assert(!bars_other&&bars_black+bars_sentinel==96u*640u&&(!halfup_diff||!floor_diff));
    token=2;
    SDL_Texture *different=SDL_CreateTexture(r,SDL_PIXELFORMAT_ABGR8888,SDL_TEXTUREACCESS_TARGET,80,60);
    assert(different && !SDL_SetRenderTarget(r,different));
    tmhOwnerPrepare(r,t,400,240);tmhOwnerCommit(12);
    f=fopen("host-owner-12.bin","rb");assert(!f);
    SDL_SetRenderTarget(r,NULL);SDL_DestroyTexture(different);SDL_DestroyTexture(t);SDL_DestroyRenderer(r);SDL_DestroyWindow(w);SDL_Quit();
}
