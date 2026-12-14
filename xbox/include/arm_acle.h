#pragma once
#include <stdint.h>
/* A portable exact equivalent of ARM's four unsigned saturating byte subtractions.
 * Used only to find a palette's maximum index after upstream LZ11 decompresses a sheet. */
static inline uint32_t __uqsub8(uint32_t a,uint32_t b) {
    uint32_t o=0;
    for (unsigned shift=0;shift<32;shift+=8) {unsigned x=(a>>shift)&255u,y=(b>>shift)&255u;o|=(x>y?x-y:0u)<<shift;}
    return o;
}
