/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "blend-proof.h"
#include <assert.h>
#include <stdio.h>

enum { IDENT, INJECT_RGB_BIAS, ALPHA_MISMATCH, MISSING, DST_SLOPE };
static bool sample(void *p, enum TmnBlendMode m, unsigned lane,
    uint8_t a,uint8_t s,uint8_t d,uint8_t *out) {
    unsigned k=*(const unsigned*)p;
    if(k==MISSING && lane==1 && d==149)return false;
    if(k==INJECT_RGB_BIAS&&lane<3)s=(uint8_t)(s+1u);
    uint8_t b=tmnBlendReference(m,a,s,d);
    if((k==ALPHA_MISMATCH&&lane==3&&d==149)||
       (k==DST_SLOPE&&lane==0&&d==255))b^=1u;
    *out=b;return true;
}
static uint8_t independently(enum TmnBlendMode m,unsigned a,unsigned s,unsigned d) {
    unsigned x = (s*(m==TMN_BLEND_PREMULT?255u:a)+d*(255u-a)+127u)/255u;
    return (uint8_t)(x>255?255:x);
}
int main(void) {
    for(unsigned m=0;m<2;m++)for(unsigned a=0;a<256;a++)
        for(unsigned s=0;s<256;s++)for(unsigned d=0;d<256;d++)
            assert(tmnBlendReference(m,a,s,d)==independently(m,a,s,d));
    unsigned ctrl=IDENT;TmnBlendProbe p={sample,&ctrl};
    const uint32_t tests[]={0x00000000u,0xff765632u,0x8f68ff00u,0xc7cae701u,
       0xf669caefu,0x7fff8000u,0x80abcdebu};
    for(unsigned m=0;m<2;m++)for(unsigned i=0;i<sizeof tests/sizeof tests[0];i++) {
        uint32_t src=tests[i],out=0;
        ctrl=IDENT;assert(tmnBlendWord(&p,m,src,&out)&&src==out);
        ctrl=INJECT_RGB_BIAS;
        assert(tmnBlendWord(&p,m,src,&out));
        assert((out>>24)==(src>>24));
        for(unsigned lane=0;lane<4;lane++)for(unsigned d=0;d<256;d++){
            uint8_t v;assert(sample(&ctrl,m,lane,(uint8_t)(src>>24),
                               (uint8_t)(out>>(lane*8u)),(uint8_t)d,&v));
            assert(v==independently(m,src>>24,(src>>(lane*8u))&255u,d));
        }
        ctrl=ALPHA_MISMATCH;out=42;assert(!tmnBlendWord(&p,m,src,&out)&&out==42);
        ctrl=MISSING;assert(!tmnBlendWord(&p,m,src,&out)&&out==42);
    }
    ctrl=DST_SLOPE;
    uint32_t out=42;
    assert(!tmnBlendWord(&p,TMN_BLEND_STRAIGHT,0xff000000u,&out)&&out==42);
    assert(!tmnBlendWord(NULL,TMN_BLEND_STRAIGHT,0,&out)&&out==42);
    puts("33554432 independent arithmetic checks; identity/compensated RGB; rejects missing/alpha/destination failures; alpha unchanged");
    return 0;
}
