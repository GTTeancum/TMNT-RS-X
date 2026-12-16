/* SPDX-License-Identifier: GPL-3.0-or-later
 * Offline calibration -> compact single-alpha lease for GPU draw planners.
 * Nonqualified outcome stays UINT16_MAX, including absent state, missing
 * samples, channel coupling and alpha-plane mismatch. No runtime ramp data. */
#ifndef TMNX_MEASURED_PROFILE_H
#define TMNX_MEASURED_PROFILE_H
#include "probe-ramp.h"
#include <string.h>
typedef struct {
    TmnBlendRamp q[2];
    const uint32_t *seed[2],*normal[2],*decorrelated[2],*depth[2];
    uint32_t rawDepth;
} TmnObservedBlend;
typedef struct {
    enum TmnBlendMode mode;
    uint8_t a;
    bool valid;
    uint16_t rgb[3][256];
} TmnBlendMap;

static inline bool tmnCalibrateMap(const TmnObservedBlend *p,enum TmnBlendMode mode,
                                   TmnBlendMap *out) {
    if(!out)return false;
    memset(out,0,sizeof *out);
    if(!p)return false;
    for(unsigned h=0;h<2;h++){
        TmnBlendProbeDiff x;
        if(p->q[h].highHalf!=h||p->q[h].alpha!=p->q[0].alpha||
           !tmnCheckRamp(p->q[h],mode,p->seed[h],p->normal[h],p->decorrelated[h],
                        p->depth[h],p->rawDepth,TMN_RAMP_WORDS,&x)||x.mismatch[3])
            return false;
        for(unsigned l=0;l<4;l++)if(x.cross[l])return false;
    }
    out->a=p->q[0].alpha;out->mode=mode;
    for(unsigned l=0;l<3;l++){
        for(unsigned s=0;s<256;s++){
            unsigned best=UINT16_MAX;
            for(unsigned c=0;c<256;c++){
                uint8_t corrected=(uint8_t)(s+c);
                unsigned d=0;
                for(;d<256;d++){
                    uint32_t v=p->normal[d>>7][(d&127u)*TMN_RAMP_W+corrected];
                    if((uint8_t)(v>>(8*l))!=tmnBlendReference(mode,out->a,(uint8_t)s,(uint8_t)d))break;
                }
                if(d==256){best=corrected;break;}
            }
            out->rgb[l][s]=(uint16_t)best;
        }
    }
    out->valid=true;return true;
}

/* Producer locks table identity to the device/output/blend configuration
 * outside this implementation; do not accept arbitrary tables from data.
 * Exact RGB transcode is O(1), never changes the alpha test or depth. */
static inline bool tmnMapWord(const TmnBlendMap *m,enum TmnBlendMode mode,uint32_t src,uint32_t *out){
    if(!m||!m->valid||!out||m->mode!=mode||m->a!=src>>24)return false;
    uint32_t v=src&0xff000000u;
    for(unsigned l=0;l<3;l++){
        unsigned corrected=m->rgb[l][(src>>(8*l))&255u];
        if(corrected>255u)return false;
        v|=corrected<<(8*l);
    }
    *out=v;return true;
}

typedef const TmnBlendMap *(*TmnBlendLookup)(void *,enum TmnBlendMode,uint8_t);

/* All-or-nothing material binding, with bitset produced by original UV/alpha
 * sample eligibility. No partial palette may escape, including overflow. */
static inline bool tmnMapPalette(TmnBlendLookup obtain,void *ctx,enum TmnBlendMode mode,
       const uint32_t *original,const uint32_t survivors[8],uint32_t corrected[256]){
    if(!obtain||!original||!survivors||!corrected||original==corrected)return false;
    uint32_t staged[256];memcpy(staged,original,sizeof staged);
    for(unsigned i=0;i<256;i++)if((survivors[i>>5]>>(i&31u))&1u){
        uint8_t a=original[i]>>24;
        if(a!=0&&a!=255&&!tmnMapWord(obtain(ctx,mode,a),mode,original[i],staged+i))return false;
    }
    memcpy(corrected,staged,sizeof staged);return true;
}
#endif
