/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "adaptive.h"
#include <assert.h>
#include <stdio.h>

enum { SP=413, DP=656, AP=672, FRAME_WORDS=(TMNX_OUT_H+1)*AP };
static const uint32_t fence=0x56fa2814u;
static uint32_t src[241*SP], oracle[FRAME_WORDS], direct[FRAME_WORDS], adaptive[FRAME_WORDS];
static TmnxScanout ref, qscan, ascan;
static TmnxDirty cache;
static TmnxAdaptive chooser;
static unsigned frames;

static void reset_output(void)
{
    for (unsigned j=0;j<FRAME_WORDS;j++) oracle[j]=direct[j]=adaptive[j]=fence;
}

static void frame(unsigned dp,unsigned w,unsigned h,bool wide)
{
    ref.wide=qscan.wide=ascan.wide=wide;
    assert(tmnxScanoutBlit(&ref,oracle,dp,src,SP,w,h,true));
    assert(tmnxDirtyPresent(&cache,&qscan,direct,dp,src,SP,w,h,false));
    assert(tmnxAdaptivePresent(&chooser,&ascan,adaptive,dp,src,SP,w,h,false));
    assert(!memcmp(direct,oracle,sizeof oracle));
    assert(!memcmp(adaptive,oracle,sizeof oracle));
    frames++;
}

static void single_spans(bool wide)
{
    /* 25-source-pixel group boundaries are at alternating 37/38 raster
       pixels at 16:9. Touch both edges of every group, including the sides. */
    for (unsigned k=0;k<16;k++){
        unsigned row=4+13*k;
        src[row*SP+25*k]^=0x000000ffu;
        src[row*SP+25*k+24]^=0x0000ff00u;
        frame(DP,400,240,wide);
        assert(cache.dirtySpans==1 && chooser.mode==1);
        if(wide)assert(cache.emittedWords==(k%2?38u:37u)*2);
    }
    src[17*SP+25+24]^=0x00220000u;
    src[17*SP+50]^=0x00005500u; /* Adjacent groups merge without dropping a pixel. */
    frame(DP,400,240,wide);
    assert(cache.dirtySpans==2 && chooser.mode==1);
    src[17*SP+25]^=0x44000000u; /* Source alpha is not a displayed change. */
    frame(DP,400,240,wide);
    assert(cache.dirtySpans==0 && chooser.d.dirtySpans==0);
}

int main(void)
{
    reset_output();
    for (unsigned y=0;y<240;y++) for(unsigned x=0;x<400;x++)
        src[y*SP+x]=((x*9127+y*35729) & 0xffffffu) | (x*270113177u);
    frame(DP,400,240,false);
    assert(chooser.mode==2);
    single_spans(false);

    /* Fitting the same source manually does not retag a cache populated on
       the other side of the switch; the bars and full picture need a rewrite. */
    qscan.wide=ascan.wide=true;
    assert(tmnxScanoutFit(&qscan,400,240) && tmnxScanoutFit(&ascan,400,240));
    frame(DP,400,240,true);
    assert(chooser.mode==2);
    single_spans(true);

    for(unsigned y=0;y<240;y++)for(unsigned x=0;x<400;x++)src[y*SP+x]^=0x00fe6ca5u;
    frame(DP,400,240,true);
    assert(chooser.mode==0 && chooser.d.emittedWords==600u*480u);
    frame(DP,400,240,true);
    assert(chooser.mode==2);
    frame(DP,400,240,false); /* Unchanged source, same framebuffer, switch back. */
    assert(chooser.mode==2);

    reset_output();
    frame(AP,400,240,false); /* Pitch change is an ownership change. */
    assert(chooser.mode==2);
    frame(AP,320,240,true); /* Non-game-sized raster stays on the generic path. */
    assert(chooser.mode==0 && !cache.valid && !chooser.live);
    assert(!tmnxAdaptivePresent(&chooser,&ascan,adaptive,639,src,SP,400,240,false));
    assert(!tmnxDirtyPresent(&cache,&qscan,direct,639,src,SP,400,240,false));
    assert(!cache.valid && !chooser.live);
    frame(AP,400,240,true);
    assert(chooser.mode==2);
    printf("PASS %u cached/dirty/dense frames: pixel parity, fences, aspect and pitch changes\n",frames);
    return 0;
}
