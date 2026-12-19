/* Xbox platform services for the original TMN3DS main/frontend/game modules. */
#include <3ds.h>
#include <SDL.h>
#include "../render/render.h"
#include "../sound/ndsp_xbox.h"
#ifdef TMNX_FRAME_TRACE
#include "tmnx-frame-trace.h"
#endif
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef TMNX_LOCAL_COOP
#include "tmnx-pad-state.h"
#endif
#ifdef TMNX_XBOX
#include <windows.h>
#include <hal/video.h>
#include "tmnx-exit-receipts.h"
#include <xboxkrnl/xboxkrnl.h>
#ifdef TMNX_LOCAL_COOP
#include <usb/libusbohci_xbox/xid_driver.h>
#include <usb/libusbohci/inc/hub.h>
#include "tmnx-xid-root.h"
#endif
#include "../render/presenter.h"
#include "../render/video-mode.h"
#ifdef TMNX_ADAPTIVE_SCANOUT
#include "../render/adaptive.h"
static TmnxAdaptive trackedOutput;
#endif
#ifndef TMNX_CRTC_SCANOUT
#define TMNX_CRTC_SCANOUT 1
#endif
#ifndef TMNX_CRTC_SEPARATE
#define TMNX_CRTC_SEPARATE 0
#endif
/* nxdk hal/video.c and pbkit/outer.h, retail 26-bit physical RAM address. */
#define TMNX_PCRTC_START 0x00600800
#define TMNX_CRTC_RAM_MASK 0x03ffffffu
extern int tmnxFsStart(void);
#else
#include <sys/time.h>
#include <time.h>
#endif
#include "thread-services.inl"
#if defined(TMNX_XBOX) && TMNX_CRTC_SCANOUT
static TmnxScanout scanout;
static uint32_t *scanoutFB;
#if TMNX_CRTC_SEPARATE
static uintptr_t originalScanoutPhys;
static void *separateScanoutFB;
#endif
#else
static SDL_Window *wnd;static SDL_Renderer *pr;static SDL_Texture *screen;
static int texw,texh;
#endif
static bool alive=true,dsMode;
static Uint64 freq,paceStart,bootCounter,bootMs;static unsigned paceTimes;
static bool init;
static PrintConsole console,*current=&console;
#ifdef TMNX_LOCAL_COOP
static SDL_GameController *pads[TMNX_LOCAL_SEATS];
static TmnxPadBank padBank;
static aptHookCookie *hook;static u32 buttons,pressed;
#else
static SDL_GameController *ctl;static aptHookCookie *hook;static u32 buttons,pressed;
#endif
static circlePosition pad;static unsigned long frame;static char where[96]="boot";
#if defined(TMNX_XBOX) && defined(TMNX_COM_DIAGNOSTICS)
static void ioout(uint16_t p,uint8_t v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
static uint8_t ioin(uint16_t p){uint8_t v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static void serialLog(const char *msg){
 static bool ok;
 if(!ok){const uint16_t si=0x2e,p=0x3f8;ioout(si,0x55);ioout(si,7);ioout(si+1,4);ioout(si,0x60);ioout(si+1,3);ioout(si,0x61);ioout(si+1,0xf8);ioout(si,0x70);ioout(si+1,4);ioout(si,0x30);ioout(si+1,1);ioout(si,0xaa);
 ioout(p+1,0);ioout(p+3,0x80);ioout(p,1);ioout(p+1,0);ioout(p+3,3);ioout(p+2,0xc7);ioout(p+4,3);ok=true;}
 for(;*msg;msg++){int limit=10000;while(limit&&!(ioin(0x3fd)&32))limit--;if(!limit)return;ioout(0x3f8,*msg);}
}
#endif
static void trace(const char*event,const char*arg){
#ifdef TMNX_XBOX
 DbgPrint("TMNX: %s %s %lu\n",event,arg?arg:"",frame);
#ifdef TMNX_COM_DIAGNOSTICS
 char msg[224];snprintf(msg,sizeof msg,"TMNX: %s %s %lu\r\n",event,arg?arg:"",frame);serialLog(msg);
#endif
#else
 fprintf(stderr,"TMNX: %s %s %lu\n",event,arg?arg:"",frame);
#endif
}
#if defined(TMNX_XBOX) && defined(TMNX_IGR_OBSERVE)
#include "igr-observe.inl"
#endif
#if defined(TMNX_XBOX) && defined(TMNX_IGR_ACTIVE)
#include "igr-active.inl"
#endif
void crashCatch(const char*thr){trace("thread",thr);}
void crashSetWhere(const char*s){if(s&&strcmp(where,s)){snprintf(where,sizeof where,"%s",s);trace("context",where);}}
void crashNewStage(void){frame=0;trace("new-stage",where);}
void crashFrame(void){frame++;}
static void clockInit(void){
 if(freq)return;freq=SDL_GetPerformanceFrequency();if(!freq)freq=1000;bootCounter=SDL_GetPerformanceCounter();
#ifdef TMNX_XBOX
 FILETIME ft;GetSystemTimeAsFileTime(&ft);u64 t=((u64)ft.dwHighDateTime<<32)|ft.dwLowDateTime;bootMs=t/10000ULL-9435484800000ULL; /* FILETIME(1601) → 1900 epoch */
#else
 bootMs=((u64)time(NULL)+2208988800ULL)*1000;
#endif
}
static u64 scaled(u64 x,u64 scale){clockInit();return (x/freq)*scale+((x%freq)*scale)/freq;}
u64 svcGetSystemTick(void){clockInit();return scaled(SDL_GetPerformanceCounter()-bootCounter,SYSCLOCK_ARM11);}
#ifdef TMNX_FRAME_TRACE
uint64_t tmnxFrameTraceCounter(void){return SDL_GetPerformanceCounter();}
uint64_t tmnxFrameTraceGameTick(uint64_t *raw){
 clockInit();
 *raw=SDL_GetPerformanceCounter();
 return scaled(*raw-bootCounter,SYSCLOCK_ARM11);
}
#endif
u64 osGetTime(void){clockInit();return bootMs+scaled(SDL_GetPerformanceCounter()-bootCounter,1000);}
void svcSleepThread(s64 ns){if(ns<=0){SDL_Delay(0);return;}Uint64 ms=(Uint64)(ns+999999)/1000000;SDL_Delay((Uint32)(ms>UINT32_MAX?UINT32_MAX:ms));}
int svcGetThreadPriority(s32 *v,int thread){(void)thread;if(!v)return -1;*v=0x30;return 0;}
void DSP_FlushDataCache(const void*p,size_t n){(void)p;(void)n;__atomic_thread_fence(__ATOMIC_SEQ_CST);}
void GSPGPU_FlushDataCache(const void*p,size_t n){DSP_FlushDataCache(p,n);tmnxTextureCacheFlush(p,n);}
void GSPGPU_InvalidateDataCache(const void*p,size_t n){DSP_FlushDataCache(p,n);tmnxTextureCacheFlush(p,n);}
void osSetSpeedupEnable(bool speed){(void)speed;} // No ARM11 CPU clock governor on Xbox.
float osGet3DSliderState(void){return 0.f;} void gfxSet3D(bool v){dsMode=v;(void)dsMode;}
int APT_CheckNew3DS(bool*v){if(!v)return -1;*v=false;return 0;} // 64 MiB is below even the Old-3DS profile.
size_t linearSpaceFree(void){
#ifdef TMNX_XBOX
 MM_STATISTICS mi={0};mi.Length=sizeof mi;return NT_SUCCESS(MmQueryStatistics(&mi))?(size_t)mi.AvailablePages*4096:0;
#else
 return 0; // A Linux harness is not a console memory gauge.
#endif
}
size_t vramSpaceFree(void){return 0;}  // No separate PICA VRAM: linearSpaceFree is the shared Xbox pool.
size_t envGetHeapSize(void){
#ifdef TMNX_XBOX
 MM_STATISTICS mi={0};mi.Length=sizeof mi;return NT_SUCCESS(MmQueryStatistics(&mi))?(size_t)mi.TotalPhysicalPages*4096:0;
#else
 return 0;
#endif
}
size_t envGetLinearHeapSize(void){return envGetHeapSize();}
void* linearAlloc(size_t size){if(!size||size>SIZE_MAX-31)return NULL;return aligned_alloc(32,(size+31)&~(size_t)31);}
void linearFree(void*p){free(p);}
#ifdef TMNX_LOCAL_COOP
static void closePad(unsigned seat)
{
#if defined(TMNX_XBOX) && defined(TMNX_IGR_OBSERVE)
 tmnxIgrForgetOwner(seat);
#endif
#if defined(TMNX_XBOX) && defined(TMNX_IGR_ACTIVE)
 tmnxIgrForgetPad(seat);
#endif
 if(pads[seat])SDL_GameControllerClose(pads[seat]);
 pads[seat]=NULL;
 tmnxPadDetach(&padBank,seat);
}
static void checkpad(void)
{
 SDL_LockJoysticks();
 for(unsigned i=0;i<TMNX_LOCAL_SEATS;i++)
  if(pads[i]&&!SDL_GameControllerGetAttached(pads[i]))closePad(i);
 const int count=SDL_NumJoysticks();
 for(int i=0;i<count;i++){
  if(!SDL_IsGameController(i))continue;
  const SDL_JoystickID id=SDL_JoystickGetDeviceInstanceID(i);
  unsigned port=0;
#ifdef TMNX_XBOX
  if(id<0)continue;
  /* Pinned SDL calls XID Detect under this joystick lock. App services
     never enumerate/reset USB. Copy only a verified root label during the
     locked scan; SDL's GetDevicePlayerIndex can silently return an index. */
  port=tmnxXidVerifiedRoot(usbh_xid_get_device_list(),(uint32_t)id,
       !!(XboxHardwareInfo.Flags & XBOX_HW_FLAG_INTERNAL_USB_HUB));
  if(!port)continue;
#endif
  const int seat=tmnxPadSeatFor(&padBank,id,port);
  if(seat<0)continue;
  SDL_GameController *c=SDL_GameControllerOpen(i);
  if(!c)continue;
  if(SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(c))!=id){SDL_GameControllerClose(c);continue;}
  pads[seat]=c;
  tmnxPadAttach(&padBank,(unsigned)seat,id,port);
 }
 SDL_UnlockJoysticks();
}
TmnxPadSample tmnxPadRead(unsigned seat)
{
 return seat<TMNX_LOCAL_SEATS?padBank.seat[seat].input:(TmnxPadSample){0};
}
void tmnxPadLobbyOpen(void){tmnxPadForgetDetachedHostSeats(&padBank);checkpad();}
#else
static void checkpad(void){if(ctl&&SDL_GameControllerGetAttached(ctl))return;
 if(ctl){
#if defined(TMNX_XBOX) && defined(TMNX_IGR_OBSERVE)
  tmnxIgrForgetOwner(0);
#endif
#if defined(TMNX_XBOX) && defined(TMNX_IGR_ACTIVE)
  tmnxIgrForgetPad(0);
#endif
  SDL_GameControllerClose(ctl);ctl=NULL;
 }
 for(int i=0;i<SDL_NumJoysticks();i++)if(SDL_IsGameController(i)&&(ctl=SDL_GameControllerOpen(i)))break;}
#endif
static void events(void){if(!init)return;SDL_Event e;while(SDL_PollEvent(&e)){if(e.type==SDL_QUIT)alive=false;
 if(e.type==SDL_CONTROLLERDEVICEADDED||e.type==SDL_CONTROLLERDEVICEREMOVED)checkpad();
 if(e.type==SDL_APP_DIDENTERFOREGROUND&&hook&&hook->fn)hook->fn(APTHOOK_ONWAKEUP,hook->user);}}
struct km{SDL_GameControllerButton key;u32 code;};static const struct km keys[]={
{SDL_CONTROLLER_BUTTON_A,KEY_A},{SDL_CONTROLLER_BUTTON_B,KEY_B},{SDL_CONTROLLER_BUTTON_X,KEY_X},{SDL_CONTROLLER_BUTTON_Y,KEY_Y},
{SDL_CONTROLLER_BUTTON_START,KEY_START},{SDL_CONTROLLER_BUTTON_BACK,KEY_SELECT},{SDL_CONTROLLER_BUTTON_DPAD_UP,KEY_DUP},{SDL_CONTROLLER_BUTTON_DPAD_DOWN,KEY_DDOWN},{SDL_CONTROLLER_BUTTON_DPAD_LEFT,KEY_DLEFT},{SDL_CONTROLLER_BUTTON_DPAD_RIGHT,KEY_DRIGHT},
{SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,KEY_ZR},{SDL_CONTROLLER_BUTTON_LEFTSHOULDER,KEY_ZL}};
#ifdef TMNX_LOCAL_COOP
static void readPad(SDL_GameController* ctl,u32* held,int* x,int* y){u32 n=0;int dx=0,dy=0;
 if(ctl){for(size_t k=0;k<sizeof keys/sizeof *keys;k++)if(SDL_GameControllerGetButton(ctl,keys[k].key))n|=keys[k].code;
 dx=SDL_GameControllerGetAxis(ctl,SDL_CONTROLLER_AXIS_LEFTX);dy=-((int)SDL_GameControllerGetAxis(ctl,SDL_CONTROLLER_AXIS_LEFTY));
 if(SDL_GameControllerGetAxis(ctl,SDL_CONTROLLER_AXIS_TRIGGERLEFT)>10000)n|=KEY_L;
 if(SDL_GameControllerGetAxis(ctl,SDL_CONTROLLER_AXIS_TRIGGERRIGHT)>10000)n|=KEY_R;}
 *x=dx*156/32768;*y=dy*156/32768;
 if(*x>46)n|=BIT(28);if(*x< -46)n|=BIT(29);if(*y>46)n|=BIT(30);if(*y< -46)n|=BIT(31);
 *held=n;
}
#ifndef TMNX_XBOX
static u32 keyboardPad(void){u32 n=0;
 const Uint8*k=SDL_GetKeyboardState(NULL); if(k[SDL_SCANCODE_Z])n|=KEY_A;if(k[SDL_SCANCODE_X])n|=KEY_B;if(k[SDL_SCANCODE_A])n|=KEY_X;if(k[SDL_SCANCODE_S])n|=KEY_Y;
 if(k[SDL_SCANCODE_RETURN])n|=KEY_START;if(k[SDL_SCANCODE_BACKSPACE])n|=KEY_SELECT;
 if(k[SDL_SCANCODE_LEFT])n|=KEY_DLEFT;if(k[SDL_SCANCODE_RIGHT])n|=KEY_DRIGHT;if(k[SDL_SCANCODE_UP])n|=KEY_DUP;if(k[SDL_SCANCODE_DOWN])n|=KEY_DDOWN;
 return n;
}
#endif
void hidScanInput(void){events();checkpad();SDL_GameControllerUpdate();
 for(unsigned i=0;i<TMNX_LOCAL_SEATS;i++){
  if(!pads[i])continue;
  u32 n;int x,y;readPad(pads[i],&n,&x,&y);tmnxPadUpdate(&padBank,i,n,x,y);
 }
 const TmnxPadSample p=tmnxPadRead(0);
 pad=(circlePosition){p.dx,p.dy};
#ifdef TMNX_XBOX
 buttons=p.held;pressed=p.down;
#ifdef TMNX_IGR_OBSERVE
 _Static_assert(TMNX_LOCAL_SEATS == TMNX_IGR_SLOTS, "observer must cover all existing seats");
 tmnxIgrObserveOwners(pads,TMNX_LOCAL_SEATS);
#endif
#ifdef TMNX_IGR_ACTIVE
 tmnxIgrAfterInput();
#endif
#else
 const u32 n=p.held|keyboardPad();pressed=n&~buttons;buttons=n;
#endif
}
#else
void hidScanInput(void){events();checkpad();SDL_GameControllerUpdate();u32 n=0;int dx=0,dy=0;
 if(ctl){for(size_t k=0;k<sizeof keys/sizeof *keys;k++)if(SDL_GameControllerGetButton(ctl,keys[k].key))n|=keys[k].code;
 dx=SDL_GameControllerGetAxis(ctl,SDL_CONTROLLER_AXIS_LEFTX);dy=-((int)SDL_GameControllerGetAxis(ctl,SDL_CONTROLLER_AXIS_LEFTY));
 if(SDL_GameControllerGetAxis(ctl,SDL_CONTROLLER_AXIS_TRIGGERLEFT)>10000)n|=KEY_L;
 if(SDL_GameControllerGetAxis(ctl,SDL_CONTROLLER_AXIS_TRIGGERRIGHT)>10000)n|=KEY_R;}
#ifndef TMNX_XBOX
 const Uint8*k=SDL_GetKeyboardState(NULL); if(k[SDL_SCANCODE_Z])n|=KEY_A;if(k[SDL_SCANCODE_X])n|=KEY_B;if(k[SDL_SCANCODE_A])n|=KEY_X;if(k[SDL_SCANCODE_S])n|=KEY_Y;
 if(k[SDL_SCANCODE_RETURN])n|=KEY_START;if(k[SDL_SCANCODE_BACKSPACE])n|=KEY_SELECT;
 if(k[SDL_SCANCODE_LEFT])n|=KEY_DLEFT;if(k[SDL_SCANCODE_RIGHT])n|=KEY_DRIGHT;if(k[SDL_SCANCODE_UP])n|=KEY_DUP;if(k[SDL_SCANCODE_DOWN])n|=KEY_DDOWN;
#endif
 pad.dx=(s16)(dx*156/32768);pad.dy=(s16)(dy*156/32768);
 if(pad.dx>46)n|=BIT(28);if(pad.dx< -46)n|=BIT(29);if(pad.dy>46)n|=BIT(30);if(pad.dy< -46)n|=BIT(31);
 pressed=n&~buttons;buttons=n;
#if defined(TMNX_XBOX) && defined(TMNX_IGR_OBSERVE)
 SDL_GameController *const one[]={ctl};
 tmnxIgrObserveOwners(one,1);
#endif
#if defined(TMNX_XBOX) && defined(TMNX_IGR_ACTIVE)
 tmnxIgrAfterInput();
#endif
}
#endif
u32 hidKeysHeld(void){return buttons;}u32 hidKeysDown(void){return pressed;}void hidCircleRead(circlePosition*d){if(d)*d=pad;}
#ifdef TMNX_FRAME_TRACE
uint8_t tmnxFrameTraceAttachedPads(void){
#ifdef TMNX_LOCAL_COOP
 uint8_t bits=0;
 for(unsigned i=0;i<TMNX_LOCAL_SEATS&&i<4;i++)
  if(padBank.seat[i].input.attached)bits|=(uint8_t)(1u<<i);
 return bits;
#else
 return ctl?1u:0u; /* currently assigned main-thread SDL input seat */
#endif
}
#endif
void aptHook(aptHookCookie*h,void(*f)(APT_HookType,void*),void*p){if(h){h->fn=f;h->user=p;hook=h;}}
bool aptMainLoop(void){events();return alive&&init;}
#ifdef TMNX_XBOX
static uintptr_t scanoutPhys;
#ifdef TMNX_COM_DIAGNOSTICS
static unsigned long scans;
static void scanReport(const char *path,const uint32_t *f,const uint32_t *p,
                       unsigned w,unsigned h,unsigned pitch){
 if(++scans>4&&scans!=60&&scans%300)return;
 char msg[160];const volatile uint32_t*d=f;
 unsigned x=319,y=239,bad=0;
#if TMNX_CRTC_SCANOUT
 /* Sparse post-sfence reads only at diagnostic frames; no WC reads in
    shipping or in ordinary frames (does not use readback as a video source). */
 for(unsigned j=0;j<8;j++){
     unsigned gx=j*TMNX_OUT_W/8;
     for(unsigned i=0;i<8;i++){
         unsigned gy=i*TMNX_OUT_H/8;
         uint32_t expected=0xff000000u;
         if(gx>=scanout.x&&gx<scanout.x+scanout.w&&gy>=scanout.y&&gy<scanout.y+scanout.h)
             expected=tmnxScanoutXrgb(p[(size_t)scanout.row[gy-scanout.y]*pitch+scanout.col[gx-scanout.x]]);
         bad+=d[(size_t)gy*TMNX_OUT_W+gx]!=expected;
     }
 }
#endif
 snprintf(msg,sizeof msg,"%s n=%lu pa=%08lx crtc=%08lx dst=%08lx src=%08lx bad=%u",
          path,scans,(unsigned long)scanoutPhys,(unsigned long)VIDEOREG(TMNX_PCRTC_START),
          (unsigned long)d[y*TMNX_OUT_W+x],(unsigned long)p[(size_t)(h/2)*pitch+(w/2)],bad);
 trace("scanout",msg);
}
#endif
static bool setVideoScanout(void){
 if(!XVideoSetMode(TMNX_OUT_W,TMNX_OUT_H,32,REFRESH_DEFAULT))return false;
 const VIDEO_MODE mode=XVideoGetMode();
 void *fb=XVideoGetFB();
 if(!fb||mode.width!=TMNX_OUT_W||mode.height!=TMNX_OUT_H||mode.bpp!=32)return false;
#if TMNX_CRTC_SCANOUT || defined(TMNX_COM_DIAGNOSTICS)
 const DWORD modeWord=tmnxVideoActiveModeWord();
 const DWORD encoder=XVideoGetEncoderSettings();
#endif
 scanoutPhys=(uintptr_t)MmGetPhysicalAddress(fb);
 if((scanoutPhys&4095u)||scanoutPhys>TMNX_CRTC_RAM_MASK-(TMNX_OUT_W*TMNX_OUT_H*4-1u))return false;
#if TMNX_CRTC_SCANOUT
 scanout.wide=tmnxVideoWidescreen(encoder,modeWord);
 scanoutFB=fb;
#if TMNX_CRTC_SEPARATE
 /* Diagnostic A/B option: prevent reuse of the current nxdk mode's base,
    to distinguish stale emulator surface caching from CPU row/format bugs.
    The normal direct path has no second buffer. */
 originalScanoutPhys=scanoutPhys;
 separateScanoutFB=MmAllocateContiguousMemoryEx(TMNX_OUT_W*TMNX_OUT_H*4,
                     0,0x02ffffffu,4096,PAGE_READWRITE|PAGE_WRITECOMBINE); /* Avoid the BIOS cache near the top of 64 MiB. */
 if(separateScanoutFB){
     uintptr_t pp=(uintptr_t)MmGetPhysicalAddress(separateScanoutFB);
     if(pp!=originalScanoutPhys&&!(pp&4095u)&&pp<=TMNX_CRTC_RAM_MASK-(TMNX_OUT_W*TMNX_OUT_H*4-1u)){
         scanoutFB=separateScanoutFB;scanoutPhys=pp;
     }else{
         MmFreeContiguousMemory(separateScanoutFB);separateScanoutFB=NULL;
     }
 }
#endif
#ifdef TMNX_ADAPTIVE_SCANOUT
 tmnxAdaptiveInvalidate(&trackedOutput);
#endif
 memset(scanoutFB,0,TMNX_OUT_W*TMNX_OUT_H*4);
 XVideoFlushFB();
 /* A CPU-written, nxdk-owned linear framebuffer; never point the CRTC at
    heap memory or an SDL image. AvSetDisplayMode sets the actual pitch. */
 if((VIDEOREG(TMNX_PCRTC_START)&TMNX_CRTC_RAM_MASK)!=scanoutPhys)
     VIDEOREG(TMNX_PCRTC_START)=(unsigned int)scanoutPhys;
 if((VIDEOREG(TMNX_PCRTC_START)&TMNX_CRTC_RAM_MASK)!=scanoutPhys){
#if TMNX_CRTC_SEPARATE
     if(separateScanoutFB){MmFreeContiguousMemory(separateScanoutFB);separateScanoutFB=NULL;}
#endif
     return false;
 }
#endif
#ifdef TMNX_COM_DIAGNOSTICS
 char s[192];
 const char *path="sdl",*aspect="4:3";
#if TMNX_CRTC_SCANOUT
 path=fb==scanoutFB?"direct":"separate";
 aspect=scanout.wide?"16:9":"4:3";
 fb=scanoutFB;
#endif
 snprintf(s,sizeof s,"path=%s %dx%dx%d@%d aspect=%s encoder=%08lx mode=%08lx pitch=%u fb=%p pa=%08lx crtc=%08lx",
          path,mode.width,mode.height,mode.bpp,mode.refresh,aspect,
          (unsigned long)encoder,(unsigned long)modeWord,
          TMNX_OUT_W*4u,fb,(unsigned long)scanoutPhys,(unsigned long)VIDEOREG(TMNX_PCRTC_START));
 trace("scanout",s);
#endif
 return true;
}
#endif
static void present(const uint32_t*p,unsigned w,unsigned h,unsigned pitch,void*ctx){
#ifdef TMNX_FRAME_TRACE
 tmnxFrameTracePresentStart();
#endif
 (void)ctx;
#if defined(TMNX_XBOX) && TMNX_CRTC_SCANOUT
#ifdef TMNX_ADAPTIVE_SCANOUT
 bool copied=tmnxAdaptivePresent(&trackedOutput,&scanout,scanoutFB,TMNX_OUT_W,p,pitch,w,h,false);
#else
 bool copied=tmnxScanoutBlit(&scanout,scanoutFB,TMNX_OUT_W,p,pitch,w,h,false);
#endif
 if(!copied){
     trace("presentation error","invalid direct scanout input");alive=false;return;
 }
 XVideoFlushFB();
#ifdef TMNX_COM_DIAGNOSTICS
 scanReport("direct",scanoutFB,p,w,h,pitch);
#endif
#else
 if(!pr||!p||!w||!h||pitch<w||w>2048||h>2048)return;
 if(!screen||texw!=(int)w||texh!=(int)h){if(screen)SDL_DestroyTexture(screen);screen=SDL_CreateTexture(pr,SDL_PIXELFORMAT_ABGR8888,SDL_TEXTUREACCESS_STREAMING,w,h);texw=w;texh=h;}
 if(!screen){trace("presentation error",SDL_GetError());alive=false;return;}
 if(SDL_UpdateTexture(screen,NULL,p,pitch*4)){trace("texture error",SDL_GetError());alive=false;return;}
 SDL_RenderClear(pr);if(SDL_RenderCopy(pr,screen,NULL,NULL)){trace("draw error",SDL_GetError());alive=false;return;}SDL_RenderPresent(pr);
#if defined(TMNX_XBOX) && defined(TMNX_COM_DIAGNOSTICS)
 scanReport("sdl",(const uint32_t*)XVideoGetFB(),p,w,h,pitch);
#endif
#endif
 /* The portable 3DS game ticks once per rendered vsync. No speedup, frameskip or dummy input. */
#ifdef TMNX_FRAME_TRACE
 tmnxFrameTracePaceStart();
#endif
 gspWaitForVBlank();
#ifdef TMNX_FRAME_TRACE
 tmnxFrameTracePaceEnd();
#endif
}
void gspWaitForVBlank(void){clockInit();Uint64 now=SDL_GetPerformanceCounter();
 if(!paceStart||now-paceStart>freq*4){paceStart=now;paceTimes=0;}
 Uint64 end=paceStart+(++paceTimes)*freq/60;
 if(now>end+freq/8){paceStart=now;paceTimes=0;return;}
#ifdef TMNX_FRAME_TRACE
 const bool traceWait=tmnxFrameTraceInDraw();
 bool waited=false;Uint64 waitBegin=0;
#endif
 while((now=SDL_GetPerformanceCounter())<end){
#ifdef TMNX_FRAME_TRACE
  if(traceWait&&!waited){waited=true;waitBegin=now;}
#endif
  Uint64 ms=(end-now)*1000/freq;if(ms>2)SDL_Delay((Uint32)(ms-1));else SDL_Delay(0);
 }
#ifdef TMNX_FRAME_TRACE
 /* Debit only the intentional wait through its deadline. Waking late
    after that deadline remains charged to non-deliberate frame wall. */
 if(waited)tmnxFrameTraceWaitLoop(waitBegin,end);
#endif
}
void gfxInitDefault(void){
#ifdef TMNX_XBOX
 trace("boot","before XVideoSetMode");if(!setVideoScanout()){trace("presentation error","no attached 640x480x32 nxdk scanout");alive=false;return;}trace("boot","after XVideoSetMode");
 trace("boot","before tmnxFsStart");if(tmnxFsStart())trace("save","no writable per-title slot; no writes to data or other saves");trace("boot","after tmnxFsStart");
#endif
 Uint32 sdlFlags=SDL_INIT_GAMECONTROLLER|SDL_INIT_TIMER;
#if !defined(TMNX_XBOX) || !TMNX_CRTC_SCANOUT
 SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"nearest");
 sdlFlags|=SDL_INIT_VIDEO;
#endif
 trace("boot","before SDL_Init");if(SDL_Init(sdlFlags)){trace("SDL_Init",SDL_GetError());alive=false;return;}
 if(!tmnxThreadsStart())trace("threads","could not start worker services; upstream synchronous fallback");
#if !defined(TMNX_XBOX) || !TMNX_CRTC_SCANOUT
 trace("boot","SDL_Init done; create window");wnd=SDL_CreateWindow("TMN3DS",SDL_WINDOWPOS_UNDEFINED,SDL_WINDOWPOS_UNDEFINED,640,480,SDL_WINDOW_SHOWN);
 trace("boot","SDL_CreateWindow done; create renderer");pr=wnd?SDL_CreateRenderer(wnd,-1,0):NULL;if(!pr){trace("SDL_CreateRenderer",SDL_GetError());alive=false;return;} 
 trace("boot","SDL_CreateRenderer done; first present");SDL_RenderSetLogicalSize(pr,400,240);SDL_SetRenderDrawColor(pr,0,0,0,255);SDL_RenderClear(pr);SDL_RenderPresent(pr);
 trace("boot","first present done");
#else
 trace("boot","direct scanout ready; SDL controls");
#endif
 tmnxRenderSetPresenter(present,NULL);clockInit();
#ifdef TMNX_FRAME_TRACE
 tmnxFrameTraceInit(SDL_GetPerformanceFrequency()); /* raw frequency, never the game clock fallback */
#endif
 trace("boot","clock ready");checkpad();init=true;trace("main","SDL platform ready");
}
#ifdef TMNX_XBOX
static TmnxExitReceipts tmnxClosedReceipts;
static bool tmnxReceiptCollected;

bool tmnxReadExitReceipts(TmnxExitReceipts *out)
{
 if(!out || !tmnxReceiptCollected)return false;
 *out=tmnxClosedReceipts;
 return true;
}
#endif
void gfxExit(void){
#ifdef TMNX_ADAPTIVE_SCANOUT
 tmnxAdaptiveInvalidate(&trackedOutput);
#endif
#ifdef TMNX_LOCAL_COOP
 init=false;tmnxThreadsStop();tmnxRenderSetPresenter(NULL,NULL);
 for(unsigned i=0;i<TMNX_LOCAL_SEATS;i++)closePad(i);
 memset(&padBank,0,sizeof(padBank));
#else
 init=false;tmnxThreadsStop();tmnxRenderSetPresenter(NULL,NULL);if(ctl)SDL_GameControllerClose(ctl);
#endif
#if !defined(TMNX_XBOX) || !TMNX_CRTC_SCANOUT
 if(screen)SDL_DestroyTexture(screen);if(pr)SDL_DestroyRenderer(pr);if(wnd)SDL_DestroyWindow(wnd);
#endif
#if defined(TMNX_XBOX) && TMNX_CRTC_SCANOUT && TMNX_CRTC_SEPARATE
 if(separateScanoutFB){
     /* Restore the HAL-owned front before releasing the private diagnostic
        binding. Never leave a scanout pointing at freed pages. */
     VIDEOREG(TMNX_PCRTC_START)=(unsigned int)originalScanoutPhys;
     if((VIDEOREG(TMNX_PCRTC_START)&TMNX_CRTC_RAM_MASK)==originalScanoutPhys)
         MmFreeContiguousMemory(separateScanoutFB);
     separateScanoutFB=NULL;
 }
#endif
 tmnxAudioPlatformShutdown();SDL_Quit();
#ifdef TMNX_XBOX
 tmnxClosedReceipts.ac97=tmnxAc97ReceiptAfterAudioClosed();
 tmnxClosedReceipts.save=tmnxSaveReceiptAfterWorkersStopped();
 tmnxReceiptCollected=true;
#endif
}
u8 *gfxGetFramebuffer(int s,int side,u16*w,u16*h){return tmnxRenderFramebuffer(s,side,w,h);}
int gfxGetScreenFormat(int s){return tmnxRenderFramebufferFormat(s);}
void consoleClear(void){current->cursorX=current->cursorY=0;}PrintConsole*consoleInit(int display,PrintConsole*p){(void)display;current=p?p:&console;return current;}
PrintConsole*consoleSelect(PrintConsole*p){PrintConsole*old=current;if(p)current=p;return old;}PrintConsole*consoleGetDefault(void){return &console;}
