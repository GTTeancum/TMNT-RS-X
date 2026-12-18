#include "bug_ring_layer.h"
#include <limits.h>
#include <math.h>

static bool covers(float left,float right,float offset)
{
    return left<offset && right>=offset;
}

bool marvel_bug_ring_melee_layers(int32_t reach_x,int32_t reach_width,
                                  MarvelRingOffsets source,unsigned *layers)
{
    if (!layers || reach_width<0 || (int64_t)reach_x+reach_width>INT32_MAX ||
        !isfinite(source.close) || !isfinite(source.medium) || !isfinite(source.far))
        return false;
    const float left=(float)reach_x-32.0f, right=(float)(reach_x+reach_width)+32.0f;
    unsigned allowed=0;
    if (covers(left,right,source.far)) allowed|=MARVEL_RING_FAR;
    if (covers(left,right,source.medium)) allowed|=MARVEL_RING_MEDIUM;
    if (covers(left,right,source.close)) allowed|=MARVEL_RING_CLOSE;
    *layers=allowed?allowed:MARVEL_RING_CLOSE;
    return true;
}

bool marvel_bug_ring_select(MarvelGameRng *rng,unsigned available,
                            unsigned left_blocked,unsigned right_blocked,
                            unsigned *layer)
{
    if (!rng || rng->next>624 || !layer || !available ||
        ((available|left_blocked|right_blocked)&~7u))
        return false;
    const unsigned eligible=available & ~(left_blocked & right_blocked);
    unsigned bit_length=0;
    /* The EXE routine named GetEnabledBitCount shifts until the word is
     * zero. It measures bit length, not the number of set bits. */
    for (unsigned value=eligible;value;value>>=1)
        ++bit_length;
    /* GetRandom uses inclusive [0, length-1] and swaps inverted bounds.
     * A zero mask still consumes a draw on [-1,0]. MaskOfEnabledBit
     * cannot find a bit there and the caller defaults to medium. */
    const double u=marvel_game_rng_sample(rng);
    int bit_ordinal=bit_length?(int)(u*(double)bit_length):(int)(u*2.0)-1;
    *layer=MARVEL_RING_MEDIUM;
    if (bit_ordinal<0)
        return true;
    for (unsigned mask=MARVEL_RING_CLOSE;mask<=MARVEL_RING_FAR;mask<<=1)
        if (eligible&mask) {
            if (bit_ordinal==0) {
                *layer=mask;
                return true;
            }
            --bit_ordinal;
        }
    return true;
}
