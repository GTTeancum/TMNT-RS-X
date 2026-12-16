/* SPDX-License-Identifier: GPL-3.0-or-later
 * Passive binding between an explicitly requested untimed slice of ordered
 * render frames and ordinary game/display reports. No input or filesystem.
 */
#ifndef TMN_TILE_TAP_H
#define TMN_TILE_TAP_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { TMN_TAP_MAX=3, TMN_TAP_MAX_PARTS=4 };
enum TmnTapType { TMN_TAP_IDLE, TMN_TAP_FRAME, TMN_TAP_LAST, TMN_TAP_FAULT };

typedef struct {
    unsigned role, count, stage, minEnemies, maxEnemies, stable;
    int gate, wave; /* -2 any gate; -1 actual open camera. -2 any wave. */
    unsigned minimumCameraStep, afterRoles;
} TmnTapRule;

typedef struct {
    unsigned frame, present, stage, enemies;
    int gate, wave, hp, camera;
    bool live;
} TmnTapScene;

typedef struct {
    unsigned stamp, role, part, renderFrame;
} TmnTapStamp;

typedef struct {
    TmnTapStamp capture;
    TmnTapScene scene;
    bool gpu;
} TmnTapFrame;

typedef struct {
    TmnTapRule rule[TMN_TAP_MAX];
    unsigned nRules, eligible[TMN_TAP_MAX], seen, complete, active, nextPart, lastStamp, prevRender;
    unsigned capturedPresent;
    TmnTapScene prior;
    TmnTapStamp captured;
    bool sawPrior, hasPending, gpu, fault;
} TmnTileTap;

typedef bool (*TmnTapRequest)(unsigned role,unsigned frames);

static inline bool tmnTapInit(TmnTileTap*t,const TmnTapRule*p,unsigned n){
    if(!t||!p||!n||n>TMN_TAP_MAX)return false;
    *t=(TmnTileTap){0};
    unsigned seen=0;
    for(unsigned i=0;i<n;i++){
        const TmnTapRule*r=p+i;
        if(!r->role||r->role>TMN_TAP_MAX||(seen&(1u<<r->role))||
           !r->count||r->count>TMN_TAP_MAX_PARTS||!r->stage||r->gate < -2||r->wave < -2||
           r->minEnemies>r->maxEnemies||r->maxEnemies>256||r->stable<2||r->stable>8||
           (r->afterRoles&~seen))return false;
        seen|=1u<<r->role;t->rule[i]=*r;
    }
    t->nRules=n;
    return true;
}

static inline bool tmnTapSample(const TmnTapRule*r,const TmnTapScene*s){
    return s->live&&s->hp>0&&s->stage==r->stage&&
        (r->gate==-2||s->gate==r->gate)&&(r->wave==-2||s->wave==r->wave)&&
        s->enemies>=r->minEnemies&&s->enemies<=r->maxEnemies;
}

static inline bool tmnTapAdjacent(const TmnTapScene*a,const TmnTapScene*b){
    return a->stage==b->stage&&a->gate==b->gate&&a->wave==b->wave&&
        (uint64_t)b->frame==(uint64_t)a->frame+1u&&
        (uint64_t)b->present==(uint64_t)a->present+1u;
}

static inline uint64_t tmnTapCameraStep(int a,int b){
    int64_t d=(int64_t)a-b;
    return (uint64_t)(d<0?-d:d);
}

static inline void tmnTapPresent(TmnTileTap*t,unsigned present,bool gpu,const TmnTapStamp*s){
    if(!t||t->fault||!s||s->stamp==t->lastStamp)return;
    if(!t->active||t->hasPending||!present||!s->renderFrame||
       (uint64_t)s->stamp!=(uint64_t)t->lastStamp+1u||
       s->role!=t->rule[t->active-1u].role||s->part!=t->nextPart||
       (t->nextPart>1&&(uint64_t)s->renderFrame!=(uint64_t)t->prevRender+1u)){
        t->fault=true;return;
    }
    t->captured=*s;t->capturedPresent=present;t->gpu=gpu;t->hasPending=true;
    t->lastStamp=s->stamp;t->prevRender=s->renderFrame;
}

static inline enum TmnTapType tmnTapScene(TmnTileTap*t,TmnTapScene s,
                 TmnTapRequest request,unsigned *armed,TmnTapFrame *out){
    if(!t||!armed||!out||!request||t->fault||!t->nRules)return TMN_TAP_FAULT;
    *armed=0;
    const bool adjacent=t->sawPrior&&tmnTapAdjacent(&t->prior,&s);
    const uint64_t travel=t->sawPrior?tmnTapCameraStep(s.camera,t->prior.camera):0;
    t->prior=s;t->sawPrior=true;
    if(t->active){
        const TmnTapRule*r=t->rule+t->active-1u;
        if(!adjacent||!t->hasPending||t->capturedPresent!=s.present||
           !tmnTapSample(r,&s)||travel<r->minimumCameraStep){t->fault=true;return TMN_TAP_FAULT;}
        *out=(TmnTapFrame){t->captured,s,t->gpu};
        t->hasPending=false;
        if(++t->nextPart > r->count){
            t->complete|=1u<<r->role;t->active=0;
            for(unsigned i=0;i<t->nRules;i++)t->eligible[i]=0;
            return TMN_TAP_LAST;
        }
        return TMN_TAP_FRAME;
    }
    for(unsigned i=0;i<t->nRules;i++){
        const TmnTapRule*r=t->rule+i;
        if((t->seen&(1u<<r->role))||(t->complete&r->afterRoles)!=r->afterRoles)continue;
        if(!tmnTapSample(r,&s)){t->eligible[i]=0;continue;}
        if(!adjacent||travel<r->minimumCameraStep)t->eligible[i]=r->minimumCameraStep?0u:1u;
        else ++t->eligible[i];
        if(t->eligible[i]>=r->stable){
            if(!request(r->role,r->count)){t->fault=true;return TMN_TAP_FAULT;}
            t->seen|=1u<<r->role;t->active=i+1;t->nextPart=1;
            *armed=r->role;return TMN_TAP_IDLE;
        }
    }
    return TMN_TAP_IDLE;
}
#endif
