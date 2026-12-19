/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Included by the pinned generated HAL, never by ordinary video/input code.
 * The active build supports its exact one-publisher analog adapter only.
 * Follow PDX's pause, bounded PCM/S/PDIF resets, then discard the old ring.
 * Keep descriptor and sample memory pinned for the warm handoff. */
int tmnxAc97IgrPreflight(void)
{
    if (tmnxAc97Receipt.incompleteReleaseObserved)
        return 0;
    if (!tmnxAc97Open)
        return 1; /* This title has no live native audio endpoint. */
    return ac97Device.mmio != NULL && !tmnxConnected &&
           ac97Device.callback == NULL && KeQueryPerformanceFrequency() >= 10;
}

static bool tmnxIgrResetChannel(volatile unsigned char *control, ULONGLONG budget)
{
    /* RUN and IRQ bits stay clear; set just the bus-master reset bit. */
    *control = 2;
    const ULONGLONG start = KeQueryPerformanceCounter();
    while (*control & 2u)
        if (KeQueryPerformanceCounter() - start >= budget)
            return false;
    return (*control & 1u) == 0;
}

int tmnxAc97IgrStop(void)
{
    if (!tmnxAc97Open)
        return 1;

    /* Preflight verified no analog IRQ/callback. The SDL publisher is
     * frozen by its owner gate, and no competing CPU can queue new DMA. */
    const ULONGLONG budget = KeQueryPerformanceFrequency() / 10u;
    if (!budget)
        return 0;
    AC97_DEVICE *d = &ac97Device;
    volatile unsigned char *regs = (volatile unsigned char *)d->mmio;
    tmnxAc97Mask(NULL); /* Pause, clear IRQ enable and acknowledge status. */
    KeRemoveQueueDpc(&DPCObject);

    bool pcm = tmnxIgrResetChannel(regs + 0x11b, budget);
    bool spdif = tmnxIgrResetChannel(regs + 0x17b, budget);
    if (!pcm || !spdif)
        return 0; /* No freeing, descriptor write, re-enable, or reboot. */

    regs[0x116] = 0xff;
    regs[0x176] = 0xff;
    for (unsigned i = 0; i != 32; ++i) {
        d->pcmOutDescriptor[i].bufferStartAddress = 0;
        d->pcmOutDescriptor[i].bufferLengthInSamples = 0;
        d->pcmOutDescriptor[i].bufferControl = 0;
        d->pcmSpdifDescriptor[i].bufferStartAddress = 0;
        d->pcmSpdifDescriptor[i].bufferLengthInSamples = 0;
        d->pcmSpdifDescriptor[i].bufferControl = 0;
    }
    d->nextDescriptor = 0;
    d->mmio[0x110 >> 2] = MmGetPhysicalAddress((void *)&d->pcmOutDescriptor[0]);
    d->mmio[0x170 >> 2] = MmGetPhysicalAddress((void *)&d->pcmSpdifDescriptor[0]);
    __asm__ __volatile__("sfence" ::: "memory");
    return 1;
}
