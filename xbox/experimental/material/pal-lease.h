/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Independent memo-slot and immutable queued GPU palette ownership. */
#ifndef TMNX_PAL_LEASE_H
#define TMNX_PAL_LEASE_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#define TMNX_PAL_NONE UINT32_MAX
static inline unsigned tmxPalSet(uint32_t key){return (key&127u)*2u;}
/* The chosen memo entry may be overwritten immediately; already emitted
   palette storage is independent and remains unchanged until the GPU fence. */
static inline unsigned tmxPalVictim(unsigned set,uint32_t key,const bool valid[2],const uint16_t leases[256]){
 if(!valid[0])return set;
 if(!valid[1])return set+1u;
 if(!leases[set])return set;
 if(!leases[set+1u])return set+1u;
 return set+((key>>8)&1u);
}
static inline unsigned tmxPalEmit(uint16_t *lease,uint32_t (*frame)[256],unsigned *used,
                                   unsigned capacity,const uint32_t *memo){
 if(*lease)return (unsigned)*lease-1u;
 if(*used>=capacity)return TMNX_PAL_NONE;
 const unsigned n=*used;memcpy(frame[n],memo,sizeof(frame[0]));
 *lease=(uint16_t)(n+1u);*used=n+1u;return n;
}
#endif
