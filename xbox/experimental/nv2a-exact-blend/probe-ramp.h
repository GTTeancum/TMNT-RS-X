/* SPDX-License-Identifier: GPL-3.0-or-later
 * A backend submits two exact unfiltered rectangles to the same GPU target:
 * seeded destination (blending off), then a straight/premultiplied source
 * (same states as the normal indexed-sprite pass). No inter-rectangle copy.
 * A retired diagnostic reads raw ARGB, not the display (which forces A=255).
 * Rig must separately validate full D24 and the base-pass sentinel. */
#ifndef TMNX_PROBE_RAMP_H
#define TMNX_PROBE_RAMP_H
#include "blend-proof.h"
enum { TMN_RAMP_W=256, TMN_RAMP_H=128, TMN_RAMP_WORDS=TMN_RAMP_W*TMN_RAMP_H };
typedef struct { uint8_t alpha, highHalf, decorrelate; } TmnBlendRamp;
/* The adversarial secondary pattern preserves each lane's exhaustive
 * coverage while exposing accidental channel coupling or RB swaps. */
static inline uint8_t tmnRampSource(TmnBlendRamp q,unsigned lane,unsigned x) {
    if(lane==3)return q.alpha;
    return (uint8_t)(x+(q.decorrelate?lane*53u:0));
}
static inline uint8_t tmnRampDest(TmnBlendRamp q,unsigned lane,unsigned y) {
    return (uint8_t)((y+128u*q.highHalf)^(q.decorrelate?lane*19u:0));
}
static inline bool tmnMakeRamp(TmnBlendRamp q,uint32_t *dest,uint32_t *src,size_t words) {
    if(!dest||!src||dest==src||words!=TMN_RAMP_WORDS||q.highHalf>1||q.decorrelate>1)return false;
    for(unsigned y=0;y<TMN_RAMP_H;y++)for(unsigned x=0;x<TMN_RAMP_W;x++){
        uint32_t a=0,b=0;
        for(unsigned l=0;l<4;l++){
            a|=(uint32_t)tmnRampDest(q,l,y)<<(8*l);
            b|=(uint32_t)tmnRampSource(q,l,x)<<(8*l);
        }
        dest[y*TMN_RAMP_W+x]=a;src[y*TMN_RAMP_W+x]=b;
    }
    return true;
}
typedef struct { uint32_t mismatch[4], cross[4]; } TmnBlendProbeDiff;
/* Require two disjoint raw captures of one immutable native mode (same
 * render format and compiler/driver profile) and both 128-row halves.
 * This counts original-arity mismatches separately from cross-lane coupling. */
static inline bool tmnCheckRamp(TmnBlendRamp norm, enum TmnBlendMode m,
     const uint32_t *expectedBase,const uint32_t *normal,const uint32_t *decorrelated,
     const uint32_t *depth,uint32_t sentinel,size_t n,TmnBlendProbeDiff *out) {
    if(!expectedBase||!normal||!decorrelated||!depth||!out||
       normal==decorrelated||norm.decorrelate||norm.highHalf>1||n!=TMN_RAMP_WORDS||
       (m!=TMN_BLEND_STRAIGHT&&m!=TMN_BLEND_PREMULT))return false;
    TmnBlendProbeDiff r={0};
    for(unsigned y=0;y<TMN_RAMP_H;y++)for(unsigned x=0;x<TMN_RAMP_W;x++){
        unsigned i=y*TMN_RAMP_W+x;
        uint8_t d=tmnRampDest(norm,0,y);
        if(expectedBase[i]!=(uint32_t)d*0x01010101u||depth[i]!=sentinel)return false;
        for(unsigned lane=0;lane<4;lane++){
            unsigned shift=lane*8u;
            uint8_t s=tmnRampSource(norm,lane,x),v=normal[i]>>shift;
            if(v!=tmnBlendReference(m,norm.alpha,s,d))r.mismatch[lane]++;
            /* lane XOR is <=127, hence stays in this exhaustive half. */
            unsigned yr=y^(lane*19u),xr=lane==3?x:(x+lane*53u)&255u;
            uint8_t ref=normal[yr*TMN_RAMP_W+xr]>>shift;
            if((uint8_t)(decorrelated[i]>>shift)!=ref)r.cross[lane]++;
            /* Alpha source is constant over x, not an unconstrained color. */
            if(lane==3&&(uint8_t)(normal[y*TMN_RAMP_W]>>shift)!=v)return false;
        }
    }
    *out=r;return true;
}
#endif
