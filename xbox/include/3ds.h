#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdlib.h>
#include <limits.h>
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; typedef int16_t s16;
typedef uint32_t u32; typedef int32_t s32; typedef uint64_t u64; typedef int64_t s64;
#define U64_MAX UINT64_MAX
#define BIT(x) (1U<<(x))
enum {KEY_A=BIT(0),KEY_B=BIT(1),KEY_SELECT=BIT(2),KEY_START=BIT(3),KEY_DRIGHT=BIT(4),KEY_DLEFT=BIT(5),KEY_DUP=BIT(6),KEY_DDOWN=BIT(7),KEY_R=BIT(8),KEY_L=BIT(9),KEY_X=BIT(10),KEY_Y=BIT(11),KEY_ZL=BIT(14),KEY_ZR=BIT(15),KEY_TOUCH=BIT(20)};
#define KEY_UP (KEY_DUP|BIT(30))
#define KEY_DOWN (KEY_DDOWN|BIT(31))
#define KEY_RIGHT (KEY_DRIGHT|BIT(28))
#define KEY_LEFT (KEY_DLEFT|BIT(29))
enum {GFX_TOP,GFX_BOTTOM,GFX_LEFT=0,GFX_RIGHT=1,GSP_RGB565_OES=2,GSP_BGR8_OES=1,GSP_SCREEN_WIDTH=240,GSP_SCREEN_HEIGHT_BOTTOM=320};
typedef struct {s16 dx,dy;} circlePosition;
typedef struct { int cursorX,cursorY; } PrintConsole;
typedef int APT_HookType; typedef struct { void (*fn)(APT_HookType,void*); void*user; } aptHookCookie;
#define APTHOOK_ONWAKEUP 1
#define R_SUCCEEDED(x) ((x)>=0)
#define R_FAILED(x) ((x)<0)
#define OS_VRAM_VADDR ((uintptr_t)0x1f000000u)
#define OS_VRAM_SIZE 0x600000u
#define CUR_THREAD_HANDLE 0
#define SYSCLOCK_ARM11 268123480ULL
#define RESET_ONESHOT 0
typedef void *Thread,*LightLock,*LightSemaphore,*LightEvent;
void *linearAlloc(size_t);void linearFree(void*); size_t linearSpaceFree(void),vramSpaceFree(void);
u64 svcGetSystemTick(void),osGetTime(void);void svcSleepThread(s64);int svcGetThreadPriority(s32*,int);
Thread threadCreate(void(*)(void*),void*,size_t,int,int,bool);int threadJoin(Thread,u64);void threadFree(Thread);
void LightSemaphore_Init(LightSemaphore*,int,int), LightSemaphore_Acquire(LightSemaphore*,int),LightSemaphore_Release(LightSemaphore*,int);
void LightEvent_Init(LightEvent*,int), LightEvent_Wait(LightEvent*), LightEvent_Signal(LightEvent*);
void LightLock_Init(LightLock*),LightLock_Lock(LightLock*),LightLock_Unlock(LightLock*);
void DSP_FlushDataCache(const void*,size_t),GSPGPU_FlushDataCache(const void*,size_t),GSPGPU_InvalidateDataCache(const void*,size_t);
void osSetSpeedupEnable(bool);float osGet3DSliderState(void);bool aptMainLoop(void);void aptHook(aptHookCookie*,void(*)(APT_HookType,void*),void*);
int APT_CheckNew3DS(bool*);
void gfxInitDefault(void),gfxExit(void),gfxSet3D(bool),gspWaitForVBlank(void);u8* gfxGetFramebuffer(int,int,u16*,u16*);int gfxGetScreenFormat(int);
void hidScanInput(void);u32 hidKeysHeld(void),hidKeysDown(void);void hidCircleRead(circlePosition*);
void consoleClear(void);PrintConsole* consoleInit(int,PrintConsole*),*consoleSelect(PrintConsole*),*consoleGetDefault(void);
typedef struct{u16 index;s16 history0,history1;} ndspAdpcmData;
typedef struct {u8* data_adpcm;u32 nsamples;ndspAdpcmData* adpcm_data;bool looping;_Atomic u8 status;} ndspWaveBuf;
enum {NDSP_WBUF_FREE,NDSP_WBUF_QUEUED,NDSP_WBUF_PLAYING,NDSP_WBUF_DONE,NDSP_INTERP_POLYPHASE,NDSP_FORMAT_MONO_ADPCM,NDSP_OUTPUT_STEREO};
int ndspInit(void);void ndspExit(void),ndspSetOutputMode(int),ndspSetOutputCount(int),ndspSetMasterVol(float);
void ndspChnReset(int),ndspChnSetInterp(int,int),ndspChnSetRate(int,float),ndspChnSetFormat(int,int),ndspChnSetAdpcmCoefs(int,const u16*),ndspChnSetMix(int,const float*),ndspChnWaveBufAdd(int,ndspWaveBuf*),ndspChnWaveBufClear(int),ndspChnSetPaused(int,bool);bool ndspChnIsPlaying(int);
bool tmnxAudioQueueSfxPair(int,ndspWaveBuf*,int,ndspWaveBuf*);
#define __dmb() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#define CPU_TICKS_PER_MSEC (SYSCLOCK_ARM11/1000ULL)
size_t envGetHeapSize(void),envGetLinearHeapSize(void);
