#include <assert.h>
#include <stdio.h>
#include "../aci-ring.h"
int main(void)
{
 unsigned samples=0, releases=0;
 for(unsigned d=0;d<32;d++)for(unsigned c=0;c<32;c++)
 for(unsigned l=0;l<32;l++)for(unsigned p=0;p<32;p++)
 for(unsigned running=0;running<2;running++){
     unsigned old=(d+31u)&31u;
     bool ready=tmnxAciOlderRetired(d,c|(l<<8)|(0x1c<<16),
                                    1024u|(p<<16)|(running<<24));
     assert(ready==(running&&c==d&&l==d&&p!=old));
     if(ready){assert(c!=old && p!=old && l!=old);++releases;}
     ++samples;
 }
 assert(!tmnxAciOlderRetired(32,0,1u<<24));
 puts("all ring wraps, mixed CIV/LVI/PIV, stopped and active states checked");
 printf("%u combinations; %u permitted retirements\n", samples,releases);
}
