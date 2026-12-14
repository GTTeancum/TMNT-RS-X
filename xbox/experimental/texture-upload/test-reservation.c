/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../renderer/code/render/reservation.h"
#include <assert.h>
#include <stdio.h>
typedef struct { unsigned room,attempts,fail,release,extra; void *ptr[3]; } Mem;
static void* alloc(unsigned sz,void*c){
 Mem*m=c; unsigned n=++m->attempts;
 if(n==m->fail)return NULL;
 m->room-=txpPages(sz);
 if(n==2)m->room-=m->extra; /* competing OS allocation despite admission */
 return m->ptr[n-1]=(void*)(uintptr_t)txpPages(sz);
}
static void drop(void*p,void*c){Mem*m=c;m->room+=(unsigned)(uintptr_t)p;++m->release;}
static unsigned room(void*c){return ((Mem*)c)->room;}
int main(void){
 const unsigned kb=1024,mb=1024*kb,floor=8*mb,cap=6*mb;TxNeed q;
 TxMirror m[]={{1024*kb,true,true},{512*kb,true,false},{1024*kb,false,true},
               {512*kb,false,true},{512*kb,false,false},{64,true,false}};
 assert(!txpCheck(m,6,0,floor,cap,0,&q));
 assert(txpCheck(m,6,floor+188*kb,floor,cap,112*kb,&q));
 assert(q.selected==1540*kb&&q.need==516*kb&&q.reclaimable==1536*kb&&q.extraFree==440*kb&&q.missing==2);
 assert(!txpCheck(m,6,floor+188*kb,floor,1400*kb,112*kb,&q)); /* full selected cap */
 assert(!txpCheck(m,6,floor-2*mb,floor,cap,112*kb,&q)); /* cannot reclaim enough */
 assert(txpCheck(m,6,floor+3*mb,floor,cap,0,&q)&&!q.extraFree);
 assert(txpCheck(m,6,floor+3*mb,floor,2*mb,0,&q)&&q.extraCap==1028*kb);
 m[5].payload=0;assert(!txpCheck(m,6,floor+3*mb,floor,cap,0,&q));m[5].payload=64;
 TxReserve op={alloc,drop,room};
 unsigned n[]={512*kb,64,112*kb};
 void*out[3]={0};Mem a={.room=floor+640*kb};
 assert(txpReserve(n,3,floor,out,&op,&a)&&a.room==floor+12*kb&&a.attempts==3&&!a.release);
 for(unsigned i=0;i<3;i++){assert(out[i]);out[i]=NULL;}
 a=(Mem){.room=floor+640*kb,.fail=3};assert(!txpReserve(n,3,floor,out,&op,&a));
 assert(a.attempts==3&&a.release==2&&a.room==floor+640*kb&&!out[0]&&!out[1]&&!out[2]);
 a=(Mem){.room=floor+640*kb,.extra=20*kb};assert(!txpReserve(n,3,floor,out,&op,&a));
 assert(a.attempts==2&&a.release==2&&a.room==floor+620*kb&&!out[0]&&!out[1]&&!out[2]);
 a=(Mem){.room=floor+640*kb,.extra=20*kb};assert(!txpReserve(n,2,floor+120*kb,out,&op,&a));
 assert(a.attempts==2&&a.release==2&&!out[0]&&!out[1]);
 a=(Mem){.room=floor-4096u};assert(!txpReserve(n,3,floor,out,&op,&a)&&!a.attempts);
 a=(Mem){.room=floor+4096u};assert(!txpReserve(n,3,floor,out,&op,&a)&&!a.attempts);
 puts("reservation suite passed: full cap, true page floor, reusable mirrors, fragmentation, concurrent allocations, no partially published destinations");
}
