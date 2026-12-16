/* SPDX-License-Identifier: GPL-3.0-or-later
 * Offline/runtime admission contract for one exact destination-dependent
 * blend. The provider is an actual named native output table, not a guessed
 * formula. Read only; no render-target read, copy or GPU command here. */
#ifndef TMNX_BLEND_PROOF_H
#define TMNX_BLEND_PROOF_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

enum TmnBlendMode { TMN_BLEND_STRAIGHT, TMN_BLEND_PREMULT };
typedef bool (*TmnBlendSample)(void *context, enum TmnBlendMode mode,
    unsigned lane, uint8_t a, uint8_t s, uint8_t d, uint8_t *out);
typedef struct { TmnBlendSample sample; void *context; } TmnBlendProbe;

static inline uint8_t tmnBlendReference(enum TmnBlendMode mode, uint8_t a,
    uint8_t s, uint8_t d) {
    /* Same operation as mix()/blendNormal() in Xbox scalar renderer. */
    unsigned x=(unsigned)s*(mode==TMN_BLEND_PREMULT?255u:a)
               +(unsigned)d*(255u-a)+128u;
    x=(x+(x>>8))>>8;
    return (uint8_t)(x>255u?255u:x);
}
static inline bool tmnBlendWord(const TmnBlendProbe *p, enum TmnBlendMode mode,
    uint32_t cpuArgb, uint32_t *out) {
    if(!p||!p->sample||!out||(mode!=TMN_BLEND_STRAIGHT&&mode!=TMN_BLEND_PREMULT))
        return false;
    const uint8_t a=cpuArgb>>24;
    uint32_t encoded=(uint32_t)a<<24;
    for(unsigned lane=0;lane<4;lane++) {
        const uint8_t s=cpuArgb>>(lane*8u);
        const unsigned first=lane==3?a:0, last=lane==3?a:255;
        bool got=false;
        for(unsigned c=first;c<=last;c++) {
            /* Prefer the identity mapping; do not alter alpha or its tests. */
            const uint8_t t=lane==3?a:(uint8_t)(s+c);
            unsigned d=0;
            for(;d<256;d++) {
                uint8_t v;
                if(!p->sample(p->context,mode,lane,a,t,(uint8_t)d,&v)||
                   v!=tmnBlendReference(mode,a,s,(uint8_t)d))break;
            }
            if(d==256){encoded|=(uint32_t)t<<(lane*8u);got=true;break;}
        }
        if(!got)return false;
    }
    *out=encoded;return true;
}
#endif
