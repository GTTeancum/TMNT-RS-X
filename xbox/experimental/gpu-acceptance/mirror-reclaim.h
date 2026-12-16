/* SPDX-License-Identifier: GPL-3.0-or-later
 * Pure plan for a completed draw queue. This file never releases memory or
 * reserves GPUs. A forecast is not physical free memory or a retirement. */
#ifndef TMNX_MIRROR_RECLAIM_H
#define TMNX_MIRROR_RECLAIM_H
#include <stdbool.h>
#include <stdint.h>

enum { TG_RECLAIM_PAGE=4096, TG_RECLAIM_ROWS=128, TG_RECLAIM_LIMIT=16 };
enum TgReclaimCode {TG_RECLAIM_OK=0,TG_RECLAIM_BAD,TG_RECLAIM_NEED_FLOOR,TG_RECLAIM_IDLE_SHORT};

typedef struct {
    uint32_t bytes,age;
    bool resident,selected,leased,retired,invalid;
} TgMirrorRow;

typedef struct {
    unsigned count,slot[TG_RECLAIM_LIMIT];
    uint32_t cap_short,free_short,needed,planned_bytes,eligible_bytes;
} TgMirrorPlan;

static inline bool tgIdleMirror(const TgMirrorRow *r)
{
    return r->resident && !r->selected && !r->leased && r->retired && !r->invalid;
}

/* Protected owners are never counted. Prefer oldest first; if the bounded
 * number of oldest mirrors cannot meet the deficit, try largest-first with
 * the same retirement and safety rules. This fallback does not perform more
 * than LIMIT actual releases. Large bytes and ties are deterministic. */
static inline void tgIdlePick(const TgMirrorRow *rows,unsigned n,bool big,TgMirrorPlan *p)
{
    bool chosen[TG_RECLAIM_ROWS]={0};p->count=0;p->planned_bytes=0;
    while(p->count<TG_RECLAIM_LIMIT && p->planned_bytes<p->needed){
        unsigned a=n;
        for(unsigned j=0;j<n;j++){
            if(chosen[j]||!tgIdleMirror(&rows[j]))continue;
            if(a==n || (big&&rows[j].bytes>rows[a].bytes) ||
               ((!big||rows[j].bytes==rows[a].bytes)&&rows[j].age<rows[a].age))a=j;
        }
        if(a==n)break;
        chosen[a]=true;p->slot[p->count++]=a;p->planned_bytes+=rows[a].bytes;
    }
}

/* Mirror and fresh charges are page rounded. 'current' includes every actual
 * old resident (invalid/selected/deferred still charge) and the optional
 * resident solid page. 'fresh' includes every tentative mirror and needed
 * auxiliary page. Existing selected windows that will be replaced have no
 * advance physical credit. Caller must revalidate selected IDs and each
 * planned idle victim, and independently remeasure after actual release. */
static inline enum TgReclaimCode tgPlanIdle(const TgMirrorRow *rows,unsigned n,
          uint32_t current,uint32_t fresh,uint32_t real_free,uint32_t cap,uint32_t floor,TgMirrorPlan *p)
{
    if(!p)return TG_RECLAIM_BAD;
    *p=(TgMirrorPlan){0};
    if(!rows||n>TG_RECLAIM_ROWS||!cap||!floor||
       ((current|fresh|real_free|cap|floor)&(TG_RECLAIM_PAGE-1u)))return TG_RECLAIM_BAD;
    uint64_t used=0,idle=0;
    for(unsigned i=0;i<n;i++){
        const TgMirrorRow *r=rows+i;
        if((r->bytes&(TG_RECLAIM_PAGE-1u))||r->bytes>(1u<<20)||
           r->resident!=(r->bytes!=0)||(!r->resident&&r->leased))return TG_RECLAIM_BAD;
        used+=r->bytes;
        if(tgIdleMirror(r))idle+=r->bytes;
    }
    if(used>current || (uint64_t)current-used>TG_RECLAIM_PAGE)return TG_RECLAIM_BAD;
    p->eligible_bytes=(uint32_t)idle;
    const uint64_t peak=(uint64_t)current+fresh, target=(uint64_t)floor+fresh;
    const uint64_t a=peak>cap?peak-cap:0,b=target>real_free?target-real_free:0;
    if(a>UINT32_MAX||b>UINT32_MAX)return TG_RECLAIM_BAD;
    p->cap_short=(uint32_t)a;p->free_short=(uint32_t)b;p->needed=p->cap_short>p->free_short?p->cap_short:p->free_short;
    if(!real_free)return TG_RECLAIM_NEED_FLOOR;
    if(!p->needed)return TG_RECLAIM_OK;
    if(fresh>cap||idle<p->needed)return TG_RECLAIM_IDLE_SHORT;
    tgIdlePick(rows,n,false,p);
    if(p->planned_bytes<p->needed)tgIdlePick(rows,n,true,p);
    if(p->planned_bytes<p->needed){p->count=0;p->planned_bytes=0;return TG_RECLAIM_IDLE_SHORT;}
    return TG_RECLAIM_OK;
}
#endif
