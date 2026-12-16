/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "probe-ramp.h"
#include <assert.h>
#include <stdio.h>
static uint32_t base[TMN_RAMP_WORDS],s[TMN_RAMP_WORDS];
static uint32_t normal[TMN_RAMP_WORDS],dec[TMN_RAMP_WORDS],depth[TMN_RAMP_WORDS];
static void model(uint32_t *out,unsigned dirty,enum TmnBlendMode mode,unsigned alpha){
    for(unsigned i=0;i<TMN_RAMP_WORDS;i++){
        uint32_t a=0;
        for(unsigned l=0;l<4;l++){
            uint8_t v=tmnBlendReference(mode,alpha,s[i]>>(8*l),base[i]>>(8*l));
            a|=(uint32_t)v<<(8*l);
        }
        out[i]=a^(i==731u?dirty:0);
    }
}
int main(void){
    for(unsigned a=1;a<256;a+=22)for(unsigned p=0;p<2;p++)for(unsigned hi=0;hi<2;hi++){
        TmnBlendRamp q={a,hi,0}; TmnBlendProbeDiff r;
        assert(tmnMakeRamp(q,base,s,TMN_RAMP_WORDS));model(normal,0,p,a);
        for(unsigned i=0;i<TMN_RAMP_WORDS;i++)depth[i]=0x817ff000u;
        q.decorrelate=1;assert(tmnMakeRamp(q,base,s,TMN_RAMP_WORDS));model(dec,0,p,a);
        q.decorrelate=0;assert(tmnMakeRamp(q,base,s,TMN_RAMP_WORDS));
        assert(tmnCheckRamp(q,p,base,normal,dec,depth,0x817ff000u,TMN_RAMP_WORDS,&r));
        for(unsigned l=0;l<4;l++)assert(!r.cross[l]&&!r.mismatch[l]);
        dec[731]^=0x0100;
        assert(tmnCheckRamp(q,p,base,normal,dec,depth,0x817ff000u,TMN_RAMP_WORDS,&r));
        assert(r.cross[1]==1&&!r.mismatch[1]);dec[731]^=0x0100;
        normal[731]^=0x01;
        assert(tmnCheckRamp(q,p,base,normal,dec,depth,0x817ff000u,TMN_RAMP_WORDS,&r));
        assert(r.mismatch[0]==1);normal[731]^=0x01;
        depth[1]^=1;
        assert(!tmnCheckRamp(q,p,base,normal,dec,depth,0x817ff000u,TMN_RAMP_WORDS,&r));
    }
    puts("Two balanced 256x128 raw halves: separate RGB/alpha cross-channel, mismatch and D24 sentinels passed");
}
