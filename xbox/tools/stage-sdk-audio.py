#!/usr/bin/env python3
"""Derive two hash-checked audio adapter sources; never modify the SDK. Original source licenses/headers are retained."""
from pathlib import Path
import sys,hashlib
h,s,o=map(Path,sys.argv[1:]);assert hashlib.sha256(h.read_bytes()).hexdigest()=='6cf57fc5946c614acdae37194a03cb2b850f722e160bbcf43b84d15646b335ec'
assert hashlib.sha256(s.read_bytes()).hexdigest()=='755c47ac302cc09238dc4f56e47698e16d9513f7591064cdeab9f5acf9cbc687'
def swap(t,a,b):
 assert t.count(a)==1,a;return t.replace(a,b,1)
t=swap(h.read_text(),'static KINTERRUPT InterruptObject;', '''/* Altered for original TMN3DS Xbox platform: endpoint teardown belongs to
 * the final logical owner. Do not initialize a connected interrupt twice. */
static bool tmnxAc97Open,tmnxConnected;
static TmnxAc97ExitReceipt tmnxAc97Receipt;
static KINTERRUPT InterruptObject;''')
t=swap(t,'#include <hal/audio.h>','#include <hal/audio.h>\n#include "tmnx-exit-receipts.h"')
t=swap(t,'\tKeConnectInterrupt(&InterruptObject);', '''    tmnxConnected = KeConnectInterrupt(&InterruptObject);
    tmnxAc97Open = true;
    tmnxAc97Receipt.last = TMNX_AC97_OPEN_NO_RELEASE_RESULT;''')
t+='''
/* NT synchronize runs on this single-processor system at the device's DIRQL. */
static BOOLEAN NTAPI tmnxAc97Mask(PVOID arg)
{
    (void)arg;
    volatile unsigned char *p=(volatile unsigned char *)ac97Device.mmio;
    p[0x11b] = 0; p[0x17b] = 0;      /* clear RUN and IRQ enables */
    p[0x116] = 0xff; p[0x176] = 0xff;
    ac97Device.callback = NULL;
    ac97Device.callbackData = NULL;
    return TRUE;
}
int tmnxAc97Release(void)
{
    if (!tmnxAc97Open) return 1;
    if (tmnxConnected) {
        KeSynchronizeExecution(&InterruptObject,tmnxAc97Mask,NULL);
        KeDisconnectInterrupt(&InterruptObject);
        tmnxConnected=false;
    } else tmnxAc97Mask(NULL);
    KeRemoveQueueDpc(&DPCObject);
    /* Never give SRAM/DMA buffers back to the heap until **both** engines
       advertise DMA Controller Halted. On strange hardware retain the small
       buffers until the process exits rather than freeing live DMA. */
    volatile unsigned char *p=(volatile unsigned char *)ac97Device.mmio;
    LARGE_INTEGER gap;gap.QuadPart=-10000;
    for (int i=0; i<300; i++) {
        if ((p[0x116]&1) && (p[0x176]&1)) {
            MmLockUnlockBufferPages((PVOID)&ac97Device,sizeof(ac97Device),TRUE);
            tmnxAc97Open=false;
            tmnxAc97Receipt.last = TMNX_AC97_RELEASE_SAW_BOTH_DCH;
            return 1;
        }
        KeDelayExecutionThread(KernelMode,FALSE,&gap);
    }
    tmnxAc97Receipt.last = TMNX_AC97_RELEASE_NO_DCH_PROOF;
    tmnxAc97Receipt.incompleteReleaseObserved = true;
    return 0;
}
TmnxAc97ExitReceipt tmnxAc97ReceiptAfterAudioClosed(void)
{
    return tmnxAc97Receipt; /* The final audio owner reads after close. */
}
'''
(o/'hal_audio_release.c').write_text(t)
t=swap(s.read_text(),'#include "SDL_audio.h"','#include "SDL_audio.h"\n#include "SDL_timer.h"');t=swap(t,'    /* Reset hardware and disable callback */\n    XAudioInit(16, 2, NULL, NULL);','''    /* Altered TMN3DS Xbox platform: detach the live device instead of a
       second XAudioInit which registers a second ISR for the same object. */
    extern int tmnxAc97Release(void);
    int dma_stopped = tmnxAc97Release();''')
t=swap(t,'if (_this->hidden->buffers[i] != NULL)', 'if (dma_stopped && _this->hidden->buffers[i] != NULL)')
t=swap(t,'    SDL_SemWait(_this->hidden->playsem);', '''    /* A native AC97 event still owns buffer readiness. Polling the shutdown
       flag is only to unblock final teardown when no IRQ can signal again.
       No timeout may advance/reuse a live DMA buffer. */
    while (!SDL_AtomicGet(&_this->shutdown)) {
        int status=SDL_SemWaitTimeout(_this->hidden->playsem, 48);
        if (status == 0) break;
        if (status < 0) SDL_Delay(1);
    }''')
(o/'sdl_xbox_audio_release.c').write_text(t)
