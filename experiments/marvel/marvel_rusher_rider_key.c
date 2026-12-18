#include "marvel_rusher_rider_key.h"
#include "random.h"

#include <string.h>

static uint32_t deterministic_guid_hash(const uint8_t id[16])
{
    static const char hex[]="0123456789abcdef";
    char d[36];
    unsigned n=0;
    for(unsigned i=0;i<16;++i) {
        if(i==4||i==6||i==8||i==10) d[n++]='-';
        d[n++]=hex[id[i]>>4];
        d[n++]=hex[id[i]&15u];
    }
    uint32_t even=UINT32_C(352654597),odd=even;
    for(unsigned i=0;i<36;i+=2) {
        even=(even*UINT32_C(33))^(uint32_t)(uint8_t)d[i];
        odd=(odd*UINT32_C(33))^(uint32_t)(uint8_t)d[i+1];
    }
    const uint32_t hash=even+odd*UINT32_C(1566083941);
    return hash?hash:UINT32_C(1);
}

bool marvel_rusher_rider_key(const uint8_t id[16],bool path,bool moving,
    int32_t max_drops,int32_t ordinal,uint8_t out[16])
{
    if(!id||!out||!path||ordinal<0||
       (moving ? ordinal>=max_drops : ordinal!=0))
        return false;
    /* The source specifically uses the signed Int32 constructor (unchecked
     * low 32 bits forwarded to init_genrand), not its default entropy ctor. */
    const uint32_t seed=deterministic_guid_hash(id)+
        (moving?(uint32_t)ordinal*UINT32_C(10):UINT32_C(0));
    const int32_t signed_seed = seed <= INT32_MAX ? (int32_t)seed :
        (int32_t)((int64_t)seed - INT64_C(4294967296));
    Random rng;
    randomSeed(&rng, signed_seed);
    uint8_t bytes[16];
    for(unsigned i=0;i<16;++i)
        bytes[i]=(uint8_t)randomNextRange(&rng,0,256);
    /* new Guid(byte[]) interprets first 32/16/16-bit fields little-endian. */
    static const unsigned textual_order[]={3,2,1,0,5,4,7,6,8,9,10,11,12,13,14,15};
    uint8_t key[16];
    for(unsigned i=0;i<16;++i) key[i]=bytes[textual_order[i]];
    memcpy(out,key,sizeof key);
    return true;
}
