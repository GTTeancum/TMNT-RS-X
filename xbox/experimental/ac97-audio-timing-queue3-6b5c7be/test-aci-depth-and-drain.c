#define TMNX_AUDIO_DIAGNOSTICS 1
#include <stdbool.h>
#include <stdio.h>
#include <assert.h>
#include "aci-ring.h"
/* Conservative bounded active range, using the sampled device state. */
static bool retires(unsigned newest,unsigned depth,unsigned a,unsigned b) {
    if (newest>=32 || ((a>>8)&31u)!=newest || !((b>>24)&1u)) return false;
    unsigned old=(newest+33u-depth)&31u, civ=a&31u, piv=(b>>16)&31u;
    unsigned d=(civ+32u-old)&31u;
    return d>0 && d<depth && piv!=old;
}
int main(void) {
    unsigned checked=0, positives3=0;
    for(unsigned n=0;n<32;n++) for(unsigned civ=0;civ<32;civ++)
    for(unsigned lvi=0;lvi<32;lvi++) for(unsigned piv=0;piv<32;piv++)
    for(unsigned run=0;run<2;run++) {
        unsigned a=civ|(lvi<<8), b=(piv<<16)|(run<<24);
        assert(retires(n,2,a,b)==tmnxAciOlderRetired(n,a,b));
        assert(retires(n,3,a,b)==tmnxAciOldestOfThreeRetired(n,a,b));
        if(tmnxAciOldestOfThreeRetired(n,a,b)){
            unsigned old=(n+30)&31u;
            assert(piv!=old);
            for(unsigned k=civ;;k=(k+1)&31u){ assert(k!=old); if(k==lvi)break; }
            ++positives3;
        }
        ++checked;
    }
    unsigned end=0, end_positive=0;
    for(unsigned n=0;n<32;n++) for(unsigned c=0;c<32;c++) for(unsigned l=0;l<32;l++)
    for(unsigned sr=0;sr<4;sr++) for(unsigned run=0;run<2;run++) for(unsigned rem=0;rem<2;rem++){
        bool b=tmnxAciEndOfList(n,c|(l<<8)|(sr<<16),rem|(run<<24));
        assert(b==(c==n&&l==n&&sr==3&&run&&!rem));
        end_positive+=b; ++end;
    }
    assert(end_positive==32);
    printf("%u drain states\n",end);
    unsigned desc=2, nextpage=1, oldest[(3)]={2,0,1};
    for(unsigned i=0;i<1024;i++) {
        assert(oldest[nextpage]==((desc+30)&31u));
        desc=(desc+1)&31u; oldest[nextpage]=desc; nextpage=(nextpage+1)%3;
    }
    printf("%u ownership states, %u valid retirements at depth three, 1,024 publishes across both wraps\n",checked,positives3);
}
