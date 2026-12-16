/* The mock only checks the manual device contract; no gameplay linked. */
#define _POSIX_C_SOURCE 200809L
#include "manual.h"
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

uint64_t tmhRawCounter(void){
 struct timespec t;
 if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;
 return (uint64_t)t.tv_sec*UINT64_C(1000000000)+(uint64_t)t.tv_nsec;
}
int main(void){
 uint32_t curr=0,prev=0;
 unsigned frame=0;
 while(tmhInputBoundary(&curr,"synthetic-device-test",frame)){
    prev=(curr&~prev);
    printf("frame=%u held=%" PRIu32 " down=%" PRIu32 " time=%" PRIu64 "\n",++frame,curr,prev,tmhEffectiveCounter());
    fflush(stdout);prev=curr;
    tmhObservedPresent();
    struct timespec t={0,1200000};nanosleep(&t,0);
 }
 return 0;
}
