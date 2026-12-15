/* SPDX-License-Identifier: GPL-3.0-or-later
   Independent dense Morton/alpha/D24 expectation. No proprietary data. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define TMNX_TD_VALIDATOR_ONLY 1
#include "sample.h"
#include "packed-span.inl"
#include "packed-rowplan.inl"

static uint32_t state=0xbad57e5u;
static uint32_t rnd(void){state^=state<<13;state^=state>>17;state^=state<<5;return state;}
static void wr32(uint8_t*p,uint32_t n){for(unsigned j=0;j<4;j++)p[j]=(uint8_t)(n>>(8*j));}
static unsigned spread(unsigned n){unsigned s=0;for(unsigned j=0;j<3;j++)s|=((n>>j)&1u)<<(j*2);return s;}
static unsigned ox(unsigned n){return (n/8u)*64u+spread(n%8u);}
static unsigned oy(unsigned n,unsigned w){return (n/8u)*(w*8u)+2u*spread(n%8u);}
static unsigned limit(int n,unsigned width){if(n<0)return 0;if((unsigned)n>=width)return width-1u;return (unsigned)n;}
static uint64_t pixels,uniqueBases,reusedBases,accepted,refused;
static void probe(unsigned tw,unsigned th,unsigned shift,unsigned keyBytes){
    const unsigned raw=tw*th,bs=1u<<shift,blocks=raw/bs;
    if(raw%bs||!blocks||tw*8u%bs)return;
    const unsigned distinct=blocks<(keyBytes==1?21u:277u)?blocks:(keyBytes==1?21u:277u);
    const unsigned dict=36u+blocks*keyBytes,total=dict+distinct*bs;
    uint8_t *p=calloc(1,total),*plain=malloc(raw);
    assert(p&&plain);memcpy(p,"TD01",4);p[12]=(uint8_t)shift;p[14]=(uint8_t)keyBytes;
    wr32(p+4,raw);wr32(p+8,blocks);wr32(p+16,distinct);wr32(p+20,36u);wr32(p+24,dict);wr32(p+28,total);
    for(unsigned i=dict;i<total;i++)p[i]=(uint8_t)rnd();
    for(unsigned i=0;i<blocks;i++){
        unsigned key=i+1==blocks?distinct-1u:rnd()%distinct;
        p[36u+i*keyBytes]=(uint8_t)key;
        if(keyBytes==2)p[36u+i*keyBytes+1]=(uint8_t)(key>>8);
        memcpy(plain+i*bs,p+dict+key*bs,bs);
    }
    TmTd m;assert(td_open(&m,p,total,raw));
    enum {WORDS=1034, EDGE=3};
    uint32_t want[WORDS],got[WORDS],zd[WORDS],zg[WORDS],pal[256];
    unsigned cols[1024];
    TmnxPackedRun ranges[256];unsigned nr;
    for(unsigned test=0;test<16;test++){
        const unsigned width=test%4==0?32u:test%4==1?1024u:test%4==2?400u:32u+rnd()%993u;
        const int start=(int)(rnd()%tw)-(int)(tw/3u);
        const unsigned scale=1u+rnd()%79u;
        for(unsigned i=0;i<width;i++){
            unsigned f=(test&1u)?width-1-i:i;
            cols[i]=ox(limit(start+(int)((scale*f+13u)/32u),tw));
        }
        if(!tmnxPackedRuns(&m,tw,cols,width,ranges,&nr)){++refused;continue;}
        ++accepted;
        TmnxRowPlan plan;
        tmnxRowPlanInit(&plan,cols,width,&m);
        for(unsigned i=0;i<256;i++)pal[i]=(rnd()&0x00ffffffu)
                | (test%4==0 || (test%4!=1 && (rnd()&1u)) ? 0xff000000u:0);
        for(unsigned k=0;k<19;k++){
            unsigned y=k==0?0:k==1||k==2?th-1:k==3?0:k<11?(k-4u)%th:(th-1u - ((k-11u)%th));
            unsigned row=oy(y,tw),v=rnd()&0xffffffu,base=row&~m.mask;bool clip=(test&2u)!=0;
            if(plan.rowBase==base)++reusedBases;else ++uniqueBases;
            for(unsigned j=0;j<WORDS;j++){got[j]=want[j]=rnd();zg[j]=zd[j]=rnd()&0xffffffu;}
            for(unsigned x=0;x<width;x++){
                assert(row+cols[x]<raw);
                const uint32_t src=pal[plain[row+cols[x]]];
                bool a=(src>>24)==255;
                if(a)want[x+EDGE]=src;
                if(a||!clip)zd[x+EDGE]=v;
            }
            if(clip)tmnxPlanClipDepth(&plan,&m,pal,got+EDGE,zg+EDGE,nr,ranges,row,v);
            else tmnxPlanWriteDepth(&plan,&m,pal,got+EDGE,zg+EDGE,nr,ranges,row,v);
            assert(plan.rowBase==base);
            assert(!memcmp(got,want,sizeof got)&&!memcmp(zd,zg,sizeof zg));
            pixels+=width;
        }
        unsigned first=cols[0];cols[0]=tw*8u;
        assert(!tmnxPackedRuns(&m,tw,cols,width,ranges,&nr));cols[0]=first;
        assert(!tmnxPackedRuns(&m,tw,cols,31,ranges,&nr));refused+=2;
    }
    free(p);free(plain);
}
int main(void){
    for(unsigned w=8;w<=1024;w*=2)for(unsigned h=8;h<=1024;h*=4)
        for(unsigned s=3;s<=9;s++)for(unsigned kb=1;kb<=2;kb++)probe(w,h,s,kb);
    assert(pixels>5000000u&&uniqueBases>10000u&&reusedBases>10000u&&accepted>5000u);
    printf("PASS %llu oracle color+D24 pixels, %llu draw maps, %llu rejected maps, %llu new/%llu reused row bases, %zu host plan bytes.\n",
        (unsigned long long)pixels,(unsigned long long)accepted,(unsigned long long)refused,
        (unsigned long long)uniqueBases,(unsigned long long)reusedBases,sizeof(TmnxRowPlan));
}
