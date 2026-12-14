/* Xbox AC97 analogue consumer ownership, shared by the SDL driver and tests.
 * The producer has two physical audio buffers with 32 sequential BDL indices.
 * It queues d, waits for d-1 to retire, then (only then) rewrites the alternate
 * physical buffer. Stop/disable is separate and never grants ownership. */
#ifndef TMNX_ACI_RING_H
#define TMNX_ACI_RING_H
#include <stdbool.h>
#include <stdint.h>
static inline bool tmnxAciOlderRetired(unsigned newest, uint32_t civ_lvi_sr,
                                       uint32_t picb_piv_cr)
{
    const unsigned current = civ_lvi_sr & 31u;
    const unsigned last = (civ_lvi_sr >> 8) & 31u;
    const unsigned prefetched = (picb_piv_cr >> 16) & 31u;
    const unsigned retired = (newest + 31u) & 31u;
    const bool running = (picb_piv_cr >> 24) & 1u;
    /* SR's DCH may be high at end-of-list. CIV still identifies newest
       and older's descriptor is safe. Never use an interrupt flag alone. */
    return newest < 32u && running && last == newest && current == newest
        && prefetched != retired;
}
#endif
