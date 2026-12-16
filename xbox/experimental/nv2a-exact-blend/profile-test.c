/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "measured-profile.h"
#include <assert.h>
#include <stdio.h>
static uint32_t seed[2][TMN_RAMP_WORDS], src[TMN_RAMP_WORDS];
static uint32_t normal[2][TMN_RAMP_WORDS], decor[2][TMN_RAMP_WORDS], depth[2][TMN_RAMP_WORDS];
static const TmnBlendMap *lookup(void *ctx,enum TmnBlendMode m,uint8_t a) {
    TmnBlendMap *p=ctx;
    return p->a==a&&p->mode==m?p:NULL;
}
static void result(uint32_t *p,TmnBlendRamp q, enum TmnBlendMode m) {
    for(unsigned y=0;y<TMN_RAMP_H;y++)for(unsigned x=0;x<TMN_RAMP_W;x++){
        uint32_t v=0;
        for(unsigned l=0;l<4;l++){
            uint8_t s=tmnRampSource(q,l,x), d=tmnRampDest(q,l,y);
            if(l<3)s=(uint8_t)(s+1);
            v|=(uint32_t)tmnBlendReference(m,q.alpha,s,d)<<(8*l);
        }
        p[y*TMN_RAMP_W+x]=v;
    }
}
int main(void){
    for(unsigned mode=0;mode<2;mode++){
        TmnObservedBlend p={.q={{199,0,0},{199,1,0}},.rawDepth=0x41000000u};
        for(unsigned h=0;h<2;h++){
            TmnBlendRamp q=p.q[h];
            assert(tmnMakeRamp(q,seed[h],src,TMN_RAMP_WORDS));
            result(normal[h],q,mode);q.decorrelate=1;result(decor[h],q,mode);
            for(unsigned i=0;i<TMN_RAMP_WORDS;i++)depth[h][i]=p.rawDepth;
            p.seed[h]=seed[h];p.depth[h]=depth[h];p.normal[h]=normal[h];p.decorrelated[h]=decor[h];
        }
        TmnBlendMap r={0};assert(tmnCalibrateMap(&p,mode,&r));
        uint32_t original[256]={0}, out[256]={0}, sel[8]={0};
        original[13]=0xc7c05080u; original[15]=0x8faa2200u;
        sel[0]=1u<<13;assert(tmnMapPalette(lookup,&r,mode,original,sel,out));
        assert(out[13]==0xc7bf4f7fu&&out[15]==original[15]);
        sel[0]|=1u<<15;out[13]=42;assert(!tmnMapPalette(lookup,&r,mode,original,sel,out)&&out[13]==42);
        const uint32_t *keep=p.normal[1];p.normal[1]=NULL;
        assert(!tmnCalibrateMap(&p,mode,&r)&&!r.valid);p.normal[1]=keep;
        decor[1][100]^=1;
        assert(!tmnCalibrateMap(&p,mode,&r)&&!r.valid);
    }
    puts("Measured profile synthetic controls: exact compensation, immutable alpha, missing alpha/table and channel coupling fail closed");
}
