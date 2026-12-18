#include <hal/debug.h>
#include <hal/video.h>
#include <nxdk/mount.h>
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef MVF_PAD
#define SDL_MAIN_HANDLED
#include <SDL.h>
#endif

enum { SCREEN_W=640, SCREEN_H=480, MAX_FRAMES=32, MAX_SIDE=160 };
#define FRAME_FILE "D:\\marvel\\frames.mvf"

typedef struct { unsigned w,h; int x,y; uint8_t *rgba; } Frame;

static unsigned u16le(const uint8_t *p)
{
    return (unsigned)p[0] | (unsigned)p[1]<<8;
}

static int s16le(const uint8_t *p)
{
    const unsigned u=u16le(p);
    return u < 32768 ? (int)u : (int)u-65536;
}

static const char *load_strip(Frame frames[MAX_FRAMES], unsigned *count)
{
    if (!nxIsDriveMounted('D')) return "D: missing";
    FILE *fp=fopen(FRAME_FILE,"rb");
    if (!fp) return "cannot open " FRAME_FILE;
    uint8_t h[8];
    unsigned n=0;
    const char *why="invalid MVF1 header";
    if (fread(h,1,sizeof(h),fp)!=sizeof(h) ||
        memcmp(h,"MVF1",4)!=0 || u16le(h+6)!=0 ||
        (n=u16le(h+4))==0 || n>MAX_FRAMES)
        goto fail;
    for (unsigned i=0;i<n;i++) {
        Frame *f=&frames[i];
        why="truncated frame header";
        if (fread(h,1,sizeof(h),fp)!=sizeof(h)) goto fail;
        f->w=u16le(h); f->h=u16le(h+2);
        f->x=s16le(h+4); f->y=s16le(h+6);
        why="frame dimensions exceed limit";
        if (!f->w || !f->h || f->w>MAX_SIDE || f->h>MAX_SIDE) goto fail;
        const size_t bytes=(size_t)f->w*f->h*4;
        why="no sprite memory";
        f->rgba=malloc(bytes);
        if (!f->rgba) goto fail;
        why="truncated RGBA pixels";
        if (fread(f->rgba,1,bytes,fp)!=bytes) goto fail;
        why="non-binary alpha outside fixture contract";
        for (size_t p=3;p<bytes;p+=4)
            if (f->rgba[p] && f->rgba[p]!=255) goto fail;
    }
    why="unexpected trailing bytes or DVD read error";
    if (fgetc(fp)!=EOF || ferror(fp)) goto fail;
    fclose(fp);
    *count=n;
    return NULL;
fail:
    fclose(fp);
    for (unsigned i=0;i<MAX_FRAMES;i++) {
        free(frames[i].rgba);
        frames[i].rgba=NULL;
    }
    return why;
}

static void blit(uint32_t *fb,const Frame *f,int anchor_x,int anchor_y)
{
    for (unsigned y=0;y<f->h;y++) {
        const int dy=anchor_y+f->y+(int)y;
        if ((unsigned)dy>=SCREEN_H) continue;
        for (unsigned x=0;x<f->w;x++) {
            const int dx=anchor_x+f->x+(int)x;
            if ((unsigned)dx>=SCREEN_W) continue;
            const uint8_t *p=f->rgba+4*(y*f->w+x);
            if (p[3]) fb[(unsigned)dy*SCREEN_W+(unsigned)dx]=
                0xff000000u | (uint32_t)p[0]<<16 | (uint32_t)p[1]<<8 | p[2];
        }
    }
}

static void present(uint32_t *fb,const Frame *frames,unsigned i)
{
    for (size_t p=0;p<(size_t)SCREEN_W*SCREEN_H;p++) fb[p]=0xff263240u;
    blit(fb,&frames[i],SCREEN_W/2,SCREEN_H/2+40);
    XVideoFlushFB();
}

#ifdef MVF_PAD
static SDL_GameController *find_pad(void)
{
    for (int i=0;i<SDL_NumJoysticks();i++)
        if (SDL_IsGameController(i)) {
            SDL_GameController *p=SDL_GameControllerOpen(i);
            if (p) return p;
        }
    return NULL;
}
#endif

int main(void)
{
    if (!XVideoSetMode(SCREEN_W,SCREEN_H,32,REFRESH_DEFAULT))
        return 1;
    uint32_t *fb=(uint32_t *)XVideoGetFB();
    if (!fb) return 2;
    Frame frames[MAX_FRAMES]={0};
    unsigned count=0, current=0;
    const char *err=load_strip(frames,&count);
    if (err) {
        debugPrint("Marvel fixture: %s\n",err);
        for (;;) Sleep(100);
    }
    present(fb,frames,current);
#ifdef MVF_PAD
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_GAMECONTROLLER)!=0) {
        debugPrint("Controller unavailable: %s\n",SDL_GetError());
        for (;;) Sleep(100);
    }
    SDL_GameController *pad=NULL;
    int was_a=0;
    for (;;) {
        static SDL_Event ev;
        while (SDL_PollEvent(&ev)) { /* Drain and update device state. */ }
        if (pad && !SDL_GameControllerGetAttached(pad)) {
            SDL_GameControllerClose(pad);
            pad=NULL;
        }
        if (!pad) {
            pad=find_pad();
            was_a=pad && SDL_GameControllerGetButton(pad,SDL_CONTROLLER_BUTTON_A);
        } else {
            const int a=SDL_GameControllerGetButton(pad,SDL_CONTROLLER_BUTTON_A);
            if (a && !was_a) {
                current=(current+1)%count;
                XVideoWaitForVBlank();
                present(fb,frames,current);
            }
            was_a=a;
        }
        Sleep(8);
    }
#else
    for (;;) {
        Sleep(1500);
        current=(current+1)%count;
        XVideoWaitForVBlank();
        present(fb,frames,current);
    }
#endif
}

