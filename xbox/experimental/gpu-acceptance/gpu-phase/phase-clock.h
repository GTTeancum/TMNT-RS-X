/* SPDX-License-Identifier: GPL-3.0-or-later
 * Passive, fixed-size guest observation. No commands, reads of devices,
 * clocks, callbacks during capture, ownership grants, allocation, or I/O. */
#ifndef TMNX_GPU_PHASE_CLOCK_H
#define TMNX_GPU_PHASE_CLOCK_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    TP_MAX=512, TP_ROW_BYTES=112, TP_HEAD_BYTES=64
};
/* Keep semantic event IDs compact even when storage limits change. */
enum {
    TP_IN=0, TP_PACK=1, TP_PUT=2, TP_OUT=3, TP_POLL=4,
    TP_READY=5, TP_FLIP=6, TP_FLIPPED=7, TP_CLOCKS=8,
    TP_GPU=1, TP_CPU=2, TP_PROOF=4, TP_DISCARDED=8,
    TP_OPEN=1, TP_SEALED=2, TP_INVALID=3
};
typedef struct {
    uint64_t present,commit;
    uint32_t owner,edge,ticket,arm;
} TpAnchor;
typedef struct {
    uint64_t q[TP_CLOCKS];
    uint32_t ticket,offset,dma_put;
    bool bad;
} TpMarks;
typedef struct {
    uint64_t q[TP_CLOCKS],present,commit;
    uint32_t owner,edge,ticket,backend,offset,dma_put,flags,arm;
} TpSample;
typedef struct {
    TpAnchor begin,end;
    TpSample samples[TP_MAX];
    uint64_t hz;
    uint32_t count,last_ticket,state;
} TpLedger;

_Static_assert(sizeof(TpSample)==TP_ROW_BYTES,"bounded native/portable row extent");
_Static_assert(sizeof(TpLedger)<=TP_ROW_BYTES*TP_MAX+96,"bounded guest recorder storage");

static inline bool tp_page(uint32_t p){
    return p>=4096u && !(p&4095u) && p<=UINT32_C(0x04000000)-640u*480u*4u;
}
static inline bool tp_positive_edge(uint32_t p,uint32_t n){
    const uint32_t d=n-p;
    return d && d<UINT32_C(0x80000000);
}
static inline bool tp_begin(TpLedger *l,TpAnchor a,uint64_t hz){
    if(!l || l->state || !a.ticket || !a.arm || !a.commit || !a.present ||
       a.present==UINT64_MAX || !tp_page(a.owner) || hz<1000u || hz>UINT64_C(100000000000))return false;
    l->begin=a;l->count=0;l->last_ticket=a.ticket;l->hz=hz;l->state=TP_OPEN;
    return true;
}
static inline void tp_invalidate(TpLedger *l){
    if(l && !l->state)l->state=TP_INVALID;
    else if(l && l->state==TP_OPEN)l->state=TP_INVALID;
}
static inline void tp_mark(TpMarks *p,unsigned n,uint64_t q){
    if(n==TP_IN){
        /* Proof pre-reference time may be replaced before any later mark. */
        bool advanced=p->ticket || p->q[TP_PACK] || p->q[TP_OUT];
        *p=(TpMarks){.bad=advanced || !q,.q={q}};
    }else if(!q || n>=TP_CLOCKS || !p->q[TP_IN] || p->q[n])p->bad=true;
    else p->q[n]=q;
}
static inline void tp_put(TpMarks*p,uint32_t ticket,uint32_t offset,uint32_t endpoint){
    if(p->ticket || !ticket || offset<4096u || offset>=UINT32_C(0x04000000) ||
       (offset&4095u) || !endpoint || endpoint>=UINT32_C(0x04000000) || (endpoint&3u))
        p->bad=true;
    else{p->ticket=ticket;p->offset=offset;p->dma_put=endpoint;}
}
static inline bool tp_observe(TpLedger*l,const TpMarks*p,TpSample r){
    if(!l || l->state!=TP_OPEN || !p)return false;
    if(l->count>=TP_MAX){tp_invalidate(l);return false;}
    const TpSample *prev=l->count?l->samples+l->count-1u:NULL;
    const uint64_t prior_present=prev?prev->present:l->begin.present;
    uint64_t prior_q=prev?prev->commit:l->begin.commit;
    const uint32_t prior_owner=prev?prev->owner:l->begin.owner;
    const uint32_t prior_edge=prev?prev->edge:l->begin.edge;
    const unsigned mode=r.flags&(TP_CPU|TP_GPU);
    const bool gpu=mode==TP_GPU;
    if((mode!=TP_CPU && !gpu) || !tp_page(r.owner) || r.owner==prior_owner ||
       !tp_positive_edge(prior_edge,r.edge) || prior_present==UINT64_MAX ||
       r.present!=prior_present+1u || r.commit<=prior_q || (r.flags&~(unsigned)15) ||
       ((r.flags&TP_PROOF)!=0)!=!!r.arm || (r.arm && r.arm<=l->begin.arm) ||
       (gpu && (!r.ticket || r.backend!=r.ticket || (r.flags&TP_DISCARDED))) ||
       (!gpu && (r.flags&TP_PROOF)) || (!gpu && r.ticket && !(r.flags&TP_DISCARDED)) ||
       (!r.ticket && r.backend) || (r.backend && r.backend!=r.ticket) ||
       (r.ticket && (l->last_ticket==UINT32_MAX || r.ticket!=l->last_ticket+1u)) ||
       p->bad || (p->ticket && p->ticket!=r.ticket) || (r.backend && !p->ticket)){
        tp_invalidate(l);return false;
    }
    if(r.ticket){
        for(unsigned i=0;i<TP_CLOCKS;i++){
            const uint64_t q=p->q[i];
            if((!q && gpu) || (q && (q<prior_q || q>r.commit))){
                tp_invalidate(l);return false;
            }
            if(q)prior_q=q;
            r.q[i]=q;
        }
        if(!r.q[TP_IN] || !r.q[TP_OUT] ||
           (r.backend && !r.q[TP_READY]) ||
           (!r.backend && r.q[TP_READY] && !p->ticket) ||
           (!!r.q[TP_PUT] != !!p->ticket) ||
           ((r.q[TP_FLIP] || r.q[TP_FLIPPED]) && !r.backend)){
            tp_invalidate(l);return false;
        }
        r.offset=p->offset;r.dma_put=p->dma_put;l->last_ticket=r.ticket;
    }
    l->samples[l->count++]=r;
    return true;
}
static inline bool tp_seal(TpLedger*l,TpAnchor a){
    if(!l || l->state!=TP_OPEN)return false;
    const TpSample *r=l->count?l->samples+l->count-1u:NULL;
    if(!r || l->count<2u || (r->flags&(TP_GPU|TP_PROOF))!=(TP_GPU|TP_PROOF) ||
       r->present!=a.present || r->commit!=a.commit || r->owner!=a.owner ||
       r->edge!=a.edge || r->ticket!=a.ticket || r->arm!=a.arm){
        tp_invalidate(l);return false;
    }
    l->end=a;l->state=TP_SEALED;
    return true;
}
typedef bool (*TpWrite)(void*,const uint8_t*,size_t);
static inline void tp_le32(uint8_t *o,uint32_t v){
    for(unsigned i=0;i<4u;i++)o[i]=(uint8_t)(v>>(8u*i));
}
static inline void tp_le64(uint8_t *o,uint64_t v){
    for(unsigned i=0;i<8u;i++)o[i]=(uint8_t)(v>>(8u*i));
}
/* Export only via a caller-owned, untimed sink after the positive end anchor.
 * A partial/wrong stream is rejected by the length, close and binding checks. */
static inline bool tp_emit(const TpLedger *l,TpWrite put,void *ctx){
    if(!l || l->state!=TP_SEALED || !put || l->count<2u || l->count>TP_MAX)return false;
    uint8_t b[TP_ROW_BYTES]={'T','M','N','P','H','A','S','1'};
    tp_le32(b+8,l->count);tp_le32(b+12,TP_ROW_BYTES);tp_le64(b+16,l->hz);
    tp_le64(b+24,l->begin.present);tp_le64(b+32,l->begin.commit);
    tp_le32(b+40,l->begin.owner);tp_le32(b+44,l->begin.edge);
    tp_le32(b+48,l->begin.ticket);tp_le32(b+52,l->begin.arm);
    tp_le64(b+56,l->end.present);
    if(!put(ctx,b,TP_HEAD_BYTES))return false;
    for(unsigned i=0;i<l->count;i++){
        const TpSample *s=l->samples+i;
        for(unsigned n=0;n<TP_CLOCKS;n++)tp_le64(b+8*n,s->q[n]);
        tp_le64(b+64,s->present);tp_le64(b+72,s->commit);
        tp_le32(b+80,s->owner);tp_le32(b+84,s->edge);
        tp_le32(b+88,s->ticket);tp_le32(b+92,s->backend);
        tp_le32(b+96,s->offset);tp_le32(b+100,s->dma_put);
        tp_le32(b+104,s->flags);tp_le32(b+108,s->arm);
        if(!put(ctx,b,TP_ROW_BYTES))return false;
    }
    return true;
}
#endif
