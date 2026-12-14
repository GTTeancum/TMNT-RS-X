/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>
#include "../renderer/code/render/cache-trim.h"
enum {N=4};struct C{unsigned room,n,step; bool pinned[N]; unsigned bytes[N];};
static unsigned room(void*x){return ((struct C*)x)->room;}
static bool drop(void*x){struct C*c=x;for(unsigned i=0;i<N;i++)if(!c->pinned[i]&&c->bytes[i]){
 c->room+=c->step?c->bytes[i]:0u;c->bytes[i]=0;++c->n;return true;}return false;}
int main(void){struct C c={.room=8,.step=1,.pinned={true,false,false,true},.bytes={40,4,20,8}};
 TmxTrimResult a=tmxTrimTo(10,N,room,drop,&c);assert(a.evictions==1&&a.room==12&&c.bytes[0]==40&&c.bytes[3]==8);
 a=tmxTrimTo(24,N,room,drop,&c);assert(a.evictions==1&&a.room==32&&c.bytes[0]==40);
 a=tmxTrimTo(40,N,room,drop,&c);assert(!a.evictions&&a.room==32);
 c=(struct C){.room=1,.bytes={4,4,4,4}};a=tmxTrimTo(32,2,room,drop,&c);assert(a.evictions==2&&a.room==1&&c.n==2);
 c=(struct C){.bytes={4,4,4,4}};a=tmxTrimTo(32,N,room,drop,&c);assert(!a.evictions&&!c.n);
 puts("bounded pressure controls passed");}
