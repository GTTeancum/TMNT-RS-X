#include "game_rng.h"
#include <limits.h>

void marvel_game_rng_seed(MarvelGameRng *r,uint32_t seed)
{
    r->state[0]=seed;
    for (unsigned i=1;i<624;++i) {
        const uint32_t p=r->state[i-1];
        r->state[i]=UINT32_C(1812433253)*(p^(p>>30))+i;
    }
    r->next=624;
}

static uint32_t next_word(MarvelGameRng *r)
{
    if (r->next==624) {
        /* The wrap reads updated words, as in the EXE's second twist loop. */
        for (unsigned i=0;i<624;++i) {
            const uint32_t y=(r->state[i]&UINT32_C(0x80000000))|
                             (r->state[(i+1)%624]&UINT32_C(0x7fffffff));
            const uint32_t odd=(y&1u)?UINT32_C(0x9908b0df):0;
            r->state[i]=r->state[(i+397)%624]^(y>>1)^odd;
        }
        r->next=0;
    }
    uint32_t y=r->state[r->next++];
    y^=y>>11;
    y^=(y<<7)&UINT32_C(0x9d2c5680);
    y^=(y<<15)&UINT32_C(0xefc60000);
    return y^(y>>18);
}

double marvel_game_rng_sample(MarvelGameRng *r)
{
    return (double)next_word(r)*0x1p-32;
}

bool marvel_game_rng_word(MarvelGameRng *r,uint32_t *word)
{
    if (!r||!word||r->next>624) return false;
    *word=next_word(r);
    return true;
}

bool marvel_game_rng_range_i32(MarvelGameRng *r,int32_t lo,int32_t hi,int32_t *value)
{
    if (!value) return false;
    if (lo>hi) { const int32_t tmp=lo;lo=hi;hi=tmp; }
    const int64_t width=(int64_t)hi+1-(int64_t)lo;
    if (hi==INT32_MAX||width>INT32_MAX) return false; /* separate overflow route not recovered */
    uint32_t word;
    if (!marvel_game_rng_word(r,&word)) return false;
    const double unit=(double)word*0x1p-32;
    *value=lo+(int32_t)(unit*(double)width);
    return true;
}

float marvel_game_rng_range_f32(MarvelGameRng *r,float lower,float upper)
{
    if (lower>upper) {
        const float original=lower;
        lower=upper;
        upper=original;
    }
    /* Engine casts NextDouble before multiplying in its float overload. */
    const volatile float scaled=(float)marvel_game_rng_sample(r)*(upper-lower);
    return scaled+lower;
}

bool marvel_game_rng_attack(MarvelGameRng *r,const int32_t *weights,size_t count,
                            size_t *index)
{
    if (!r||!weights||!count||!index||r->next>624) return false;
    int64_t sum=0;
    for (size_t i=0;i<count;++i) {
        /* Actual eligible local choices fit this ordinary integer path.
         * Keep untraced/other-range overflow out instead of guessing. */
        if (weights[i]<0) return false;
        sum+=weights[i];
        if (sum>=INT32_MAX-1) return false;
    }
    /* ParisMath GetRandom(int,int) includes the endpoint via max+1.
     * RandomSource converts the double product to int by truncation.
     * The stock comparator then converts that integer draw to float. */
    const int32_t draw=(int32_t)(marvel_game_rng_sample(r)*(double)(sum+1));
    float bucket=(float)draw;
    for (size_t i=0;i<count;++i) {
        const float weight=(float)weights[i];
        if (weights[i]>0 && bucket<=weight) {
            *index=i;
            return true;
        }
        bucket-=weight;
    }
    *index=count-1;
    return true;
}
