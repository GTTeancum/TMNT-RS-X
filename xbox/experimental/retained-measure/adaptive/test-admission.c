/* SPDX-License-Identifier: GPL-3.0-or-later */
#define TMNX_HOST_RETAINED_BENCH
#include "retained.h"
#include <assert.h>
#include <stdio.h>

static MRetained r;
static const MSeed seed={UINT32_C(0x80408040),0};
int main(void){
    MDraw v[3]={{{0,0,400,240},1},{{25,15,100,90},2},{{50,15,80,45},3}};
    uint16_t cut[M_CELLS];bool b=false;
    assert(mGrid(&r,25,15));
    assert(mADM(&r,v,3,seed,&b,false,cut)==M_DIRECT_COLD&&b);
    mPublishDirect(&r,seed,M_DIRECT_COLD,cut,true);
    v[2].identity++;
    assert(mADM(&r,v,3,seed,&b,false,cut)==M_DIRECT_SEED&&b);
    assert(cut[18]==2); /* both exact tile contributors before the changed one */
    mPublishDirect(&r,seed,M_DIRECT_SEED,cut,true);
    v[2].identity++;
    assert(mADM(&r,v,3,seed,&b,true,cut)==M_RETAINED&&b);
    memset(r.pref,0,sizeof r.pref); /* same geometry; optional checkpoints have expired */
    assert(mADM(&r,v,3,seed,&b,true,cut)==M_DIRECT_UNFIT&&b);
    v[0].identity+=8;
    assert(mADM(&r,v,3,seed,&b,true,cut)==M_DIRECT_CHANGED&&b);
    assert(mADM(&r,v,3,(MSeed){seed.rgba,1},&b,true,cut)==M_DIRECT_COLD);
    mPublishDirect(&r,seed,M_DIRECT_CHANGED,cut,false);
    assert(!r.valid);
    assert(mADM(&r,v,3,seed,&b,true,cut)==M_DIRECT_COLD);
    puts("adaptive cold, seed, stable, one-attempt budget, dirty, and invalid state");
}
