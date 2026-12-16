/* SPDX-License-Identifier: GPL-3.0-or-later
 * Single producer, one queued page, exactly one display owner. This machine
 * does not infer GPU retirement from CPU timestamps or display readiness. */
#ifndef TMNX_RETIRE_LEASE_H
#define TMNX_RETIRE_LEASE_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

enum TmnQueueState { TMN_EMPTY,TMN_PENDING,TMN_READY,TMN_POISONED };
typedef struct {
    uint32_t address[3]; /* logical presentation identities, NOT DMA claims */
    uint32_t front,render;
    uint64_t ticket;
    enum TmnQueueState state;
} TmnQueueLease;
static inline bool tmnLeaseInit(TmnQueueLease *p,uint32_t cpu,uint32_t a,uint32_t b){
    if(!p||!cpu||!a||!b||cpu==a||cpu==b||a==b||((cpu|a|b)&4095u))return false;
    *p=(TmnQueueLease){.address={cpu,a,b},.front=cpu};
    return true;
}
static inline bool tmnLeaseIsGpuPage(const TmnQueueLease *p,uint32_t a){
    return p&&a&&(a==p->address[1]||a==p->address[2]);
}
static inline uint64_t tmnLeaseOpen(TmnQueueLease *p,uint32_t now,uint32_t write){
    if(!p||p->state!=TMN_EMPTY||p->front!=now||now==write||!tmnLeaseIsGpuPage(p,write)||
       p->ticket==UINT64_MAX)return 0;
    p->state=TMN_PENDING;p->render=write;return ++p->ticket;
}
/* retired is sampled from existing FIFO/engine completion contract after
 * protected submit, not a hypothetical vblank, time interval or CPU fence. */
static inline bool tmnLeasePoll(TmnQueueLease *p,uint64_t ticket,bool retired){
    if(!p||p->state!=TMN_PENDING||!ticket||ticket!=p->ticket||!retired)return false;
    p->state=TMN_READY;return true;
}
static inline bool tmnLeaseFlip(TmnQueueLease *p,uint64_t ticket,uint32_t before,uint32_t displayed,
                              bool edge){
    if(!p||p->state!=TMN_READY||!ticket||ticket!=p->ticket||!edge||
       before!=p->front||displayed!=p->render||before==displayed)return false;
    p->front=displayed;p->render=0;p->state=TMN_EMPTY;return true;
}
/* Drop is only permitted after a proved complete retirement and verified
 * untouched CRTC. It cannot let another owner present that discarded page. */
static inline bool tmnLeaseDrop(TmnQueueLease *p,uint64_t t,uint32_t stillFront){
    if(!p||p->state!=TMN_READY||!t||p->ticket!=t||p->front!=stillFront)return false;
    p->render=0;p->state=TMN_EMPTY;return true;
}
static inline bool tmnLeaseCpu(TmnQueueLease *p,uint32_t before,uint32_t after,bool edge){
    if(!p||p->state!=TMN_EMPTY||!edge||p->front!=before||after!=p->address[0])return false;
    p->front=after;return true;
}
/* Once poisoned, leaking/quarantining allocations is safer than reuse.
 * Callers must retain all possibly borrowed surfaces/tiles/palette DMA. */
static inline void tmnLeasePoison(TmnQueueLease *p){if(p)p->state=TMN_POISONED;}
static inline bool tmnLeaseReuse(const TmnQueueLease *p){return p&&p->state==TMN_EMPTY;}
#endif
