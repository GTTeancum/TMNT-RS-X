#!/usr/bin/env python3
"""Compose a private selectable analogue poll backend after the regular release patch."""
from pathlib import Path
import sys
o=Path(sys.argv[1])
h=o/'hal_audio_release.c';s=o/'sdl_xbox_audio_release.c'
def swap(t,a,b):
 assert t.count(a)==1,a
 return t.replace(a,b,1)
t=h.read_text()
t=swap(t,'    tmnxConnected = KeConnectInterrupt(&InterruptObject);', '''    /* The analogue fallback is single-owner and does not rely on an IRQ/DPC.
       This per-build backend is opt-in for capture on affected xemu versions. */
    if (callback != NULL) tmnxConnected = KeConnectInterrupt(&InterruptObject);
    else tmnxConnected = false;''')
t+='''

/* TMNX: this path never queues the S/PDIF engine or arms AC97 interrupts.
 * Digital-capable builds continue using the unchanged normal IRQ driver. */
int tmnxAc97SubmitAnalog(const void *buffer, unsigned bytes)
{
    AC97_DEVICE *d = &ac97Device;
    volatile unsigned char *p = (volatile unsigned char *)d->mmio;
    unsigned slot = d->nextDescriptor;
    if (!tmnxAc97Open || !buffer || !bytes || (bytes & 3) || bytes > 131068 ||
        slot >= 32) return -1;
    d->pcmOutDescriptor[slot].bufferStartAddress = MmGetPhysicalAddress((void *)buffer);
    d->pcmOutDescriptor[slot].bufferLengthInSamples = bytes / 2;
    d->pcmOutDescriptor[slot].bufferControl = 0;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    p[0x115] = slot;                        /* publish descriptor last */
    d->nextDescriptor = (slot + 1) & 31;
    return slot;
}
void tmnxAc97StartAnalog(void)
{
    volatile unsigned char *p = (volatile unsigned char *)ac97Device.mmio;
    p[0x17b] = 0;
    p[0x11b] = 1;
}
/* Two aligned single MMIO reads. CIV can advance after the first read, but
 * never reverts with our bounded ownership and must match the published LVI. */
void tmnxAc97ReadAnalog(unsigned *civ_lvi_sr, unsigned *picb_piv_cr)
{
    volatile unsigned *p = (volatile unsigned *)ac97Device.mmio;
    *civ_lvi_sr = p[0x114/4];
    *picb_piv_cr = p[0x118/4];
}
'''
h.write_text(t)
t=s.read_text()
t=swap(t,'#include <hal/audio.h>','''#include <hal/audio.h>
#include "aci-ring.h"
/* Altered TMN3DS Xbox analogue-only polling path. Exactly one SDL device/worker
 * owns submissions. Nothing in this path modifies the game mixer or NDSP. */
extern int tmnxAc97SubmitAnalog(const void *buffer, unsigned bytes);
extern void tmnxAc97StartAnalog(void);
extern void tmnxAc97ReadAnalog(unsigned *civ_lvi_sr, unsigned *picb_piv_cr);
static int tmnxPublished = -1;
_Static_assert(BUFFER_COUNT == 2, "ownership model: two buffers");''')
start=t.index('static void\nxbox_audio_callback(')
stop=t.index('static void\nXBOXAUDIO_CloseDevice(',start)
t=t[:start]+t[stop:]
t=swap(t,'''    /* Create the audio buffer semaphore; we have no buffers ready for queue */
    _this->hidden->playsem = SDL_CreateSemaphore(0);
    if (!_this->hidden->playsem) {
        return SDL_SetError("Open device failed!");
    }

    XAudioInit(16, 2, xbox_audio_callback, (void *)_this->hidden);''','''    tmnxPublished = -1;
    XAudioInit(16, 2, NULL, NULL);''')
t=swap(t,'        XAudioProvideSamples(_this->hidden->buffers[i], _this->spec.size, FALSE);','''        if (tmnxAc97SubmitAnalog(_this->hidden->buffers[i], _this->spec.size) != 0)
            return SDL_SetError("AC97 initial buffer was not published");''')
t=swap(t,'    XAudioPlay();','    tmnxAc97StartAnalog();')
old=t.index('    /* A native AC97 event still owns buffer readiness.')
end=t.index('\n    return;',old)
t=t[:old]+'''    /* Time only controls polling frequency, never grants buffer reuse. No BDL
       or mixer lock is held while waiting; SDL shutdown can always make progress.
       Kernel sleeps avoid spin-wait under CPU load. */
    while (!SDL_AtomicGet(&_this->shutdown)) {
        unsigned sample0, sample1;
        tmnxAc97ReadAnalog(&sample0, &sample1);
        if (tmnxPublished >= 0 && tmnxAciOlderRetired((unsigned)tmnxPublished, sample0, sample1)) break;
        SDL_Delay(1);
    }'''+t[end:]
t=swap(t,'    XAudioProvideSamples(_this->hidden->buffers[_this->hidden->next_buffer], _this->spec.size, FALSE);','''    tmnxPublished = tmnxAc97SubmitAnalog(_this->hidden->buffers[_this->hidden->next_buffer], _this->spec.size);
    if (tmnxPublished < 0) return; /* ownership is not returned on failure */''')
s.write_text(t)
