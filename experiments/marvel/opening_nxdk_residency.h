#ifndef OPENING_NXDK_RESIDENCY_H
#define OPENING_NXDK_RESIDENCY_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

enum { MXR_MIB=1048576, MXR_SOC_BYTES=64*MXR_MIB, MXR_MAX=512,
       MXR_MAX_RANGES=8, MXR_MAX_AXIS=4096 };
typedef enum { MXR_COLOR,MXR_ZETA,MXR_ATLAS,MXR_PALETTE,MXR_VERTEX,MXR_STAGING } MxrKind;
typedef enum { MXR_NONE,MXR_GPU_READ,MXR_GPU_WRITE } MxrAccess;
typedef enum { MXR_WORLD,MXR_SHADOW,MXR_HUD,MXR_WIPE,MXR_CONTEXT_POST,MXR_CONTEXT_DISPLAY } MxrRole;
typedef struct { uint32_t begin,end; } MxrRange; /* half-open physical memory */
typedef struct {
    uintptr_t native_identity;
    uint32_t dma_handle,dma_offset,physical_begin,allocation_bytes;
    uint16_t width,height;
    uint32_t pitch;
    uintptr_t verified_layout; /* opaque registered mode, pitch/swizzle etc */
    bool allocation_owned;    /* proved by actual provider below, not just caller bit */
} MxrPlane;
typedef struct { uint16_t slot; uint64_t generation; } MxrHandle;
typedef struct {
    MxrKind kind;
    MxrPlane p;
    uint64_t generation,last_use;
    MxrAccess last_access;
    bool reserved,retiring,external_reader; /* external reader e.g. scanout */
} MxrEntry;
typedef struct {
    void *ctx;
    MxrRange aperture[MXR_MAX_RANGES];
    unsigned aperture_count;
    uint32_t managed_budget,managed_bytes;
    uint64_t generation,issued,completed;
    bool initialized;
    /* Real DMA object/physical address, real resource installation, format,
     * full allocation incl aux/mips/padding and verified allocator ownership. */
    bool (*verify)(void *,const MxrPlane *,MxrKind);
    /* Guarantees write availability before new binding, and visibility for a
     * same-queue sample, even when last_use == the same submission serial. */
    bool (*transition)(void *,const MxrPlane *,MxrAccess,MxrAccess,uint64_t);
    /* Supplied by GPU/scanout owner, not guessed from CPU frame time. */
    bool (*completion)(void *,uint64_t);
    MxrEntry entries[MXR_MAX];
} MxrLedger;

typedef struct {
    MxrRole role;
    unsigned selector; /* exact live HUD/Wipe index, 0..4 */
    unsigned width,height;
    MxrHandle color,zeta;
} MxrTarget;
static inline bool mxr_init(MxrLedger *s,const MxrRange *ranges,unsigned nr,
    uint32_t available_total,uint32_t fixed_outside_ledger)
{
    if (!s||s->initialized||!s->verify||!s->transition||!s->completion||
        !ranges||!nr||nr>MXR_MAX_RANGES||available_total>MXR_SOC_BYTES||
        fixed_outside_ledger>=available_total) return false;
    uint32_t sum=0;
    for (unsigned i=0;i<nr;++i) {
        if (ranges[i].begin>=ranges[i].end||ranges[i].end>MXR_SOC_BYTES) return false;
        for (unsigned j=0;j<i;++j)
            if (ranges[i].begin<ranges[j].end&&ranges[j].begin<ranges[i].end) return false;
        sum+=ranges[i].end-ranges[i].begin;
    }
    uint32_t by_headroom=available_total-fixed_outside_ledger;
    memcpy(s->aperture,ranges,nr*sizeof ranges[0]); s->aperture_count=nr;
    s->managed_budget=sum<by_headroom?sum:by_headroom;
    s->managed_bytes=0; s->issued=0; s->completed=0; s->generation=0;
    memset(s->entries,0,sizeof s->entries);
    s->initialized=true;
    return true;
}
static inline bool mxr_bounds(const MxrLedger *s,MxrKind kind,const MxrPlane *p)
{
    if (!s||!s->initialized||!p||kind<MXR_COLOR||kind>MXR_STAGING||
        !p->allocation_owned||!p->native_identity||!p->verified_layout||
        !p->dma_handle||!p->allocation_bytes) return false;
    const uint64_t end=(uint64_t)p->physical_begin+p->allocation_bytes;
    bool in=false;
    for (unsigned i=0;i<s->aperture_count;++i) {
        if (p->physical_begin>=s->aperture[i].begin&&end<=s->aperture[i].end)
            { in=true;break; }
    }
    if (!in) return false;
    if (kind==MXR_COLOR||kind==MXR_ZETA) {
        if (!p->width||!p->height||p->width>MXR_MAX_AXIS||p->height>MXR_MAX_AXIS||
            p->pitch<4u*p->width||(p->pitch&63u)||(p->physical_begin&63u)||
            (p->dma_offset&63u)||p->pitch>65535u||
            (uint64_t)p->pitch*p->height>p->allocation_bytes) return false;
    }
    return s->verify(s->ctx,p,kind);
}
static inline bool mxr_admit(MxrLedger *s,MxrKind kind,const MxrPlane *p,
    bool external_reader,MxrHandle *out)
{
    if (!out||!mxr_bounds(s,kind,p)||s->generation==UINT64_MAX||
        p->allocation_bytes>s->managed_budget-s->managed_bytes) return false;
    const uint64_t pe=(uint64_t)p->physical_begin+p->allocation_bytes;
    unsigned free_slot=MXR_MAX;
    for (unsigned i=0;i<MXR_MAX;++i) {
        const MxrEntry *e=&s->entries[i];
        if (!e->reserved) { if (free_slot==MXR_MAX) free_slot=i;continue; }
        const uint64_t ee=(uint64_t)e->p.physical_begin+e->p.allocation_bytes;
        if (p->native_identity==e->p.native_identity||
            ((uint64_t)p->physical_begin<ee&&(uint64_t)e->p.physical_begin<pe)) return false;
    }
    if (free_slot==MXR_MAX) return false;
    MxrEntry *e=&s->entries[free_slot];
    *e=(MxrEntry){.kind=kind,.p=*p,.generation=++s->generation,
                  .reserved=true,.external_reader=external_reader};
    s->managed_bytes+=p->allocation_bytes;
    *out=(MxrHandle){(uint16_t)free_slot,e->generation}; return true;
}
static inline MxrEntry *mxr_get(MxrLedger *s,MxrHandle h)
{
    if (!s||!s->initialized||!h.generation||h.slot>=MXR_MAX) return NULL;
    MxrEntry *e=&s->entries[h.slot]; return e->reserved&&e->generation==h.generation?e:NULL;
}
static inline bool mxr_target(MxrLedger *s,const MxrTarget *t)
{
    if (!t||t->role<MXR_WORLD||t->role>MXR_CONTEXT_DISPLAY||
        !t->width||!t->height) return false;
    if (t->role==MXR_HUD||t->role==MXR_WIPE) { if (t->selector>4) return false; }
    else if (t->selector!=0) return false;
    if (t->role!=MXR_WORLD&&(t->width!=480||t->height!=270)) return false;
    const MxrEntry *c=mxr_get(s,t->color),*z=mxr_get(s,t->zeta);
    return c&&z&&c->kind==MXR_COLOR&&z->kind==MXR_ZETA&&!c->retiring&&!z->retiring&&
        c->p.width==t->width&&c->p.height==t->height&&
        z->p.width==t->width&&z->p.height==t->height;
}
/* Bind actual unique generations to role positions for the whole scene pass,
 * not merely valid dimensions. Includes four Stage01 local roles and optional
 * two context roles when both are modeled in this adapter. Saved enclosing
 * output may reference a member by identity without adding a duplicate role. */
static inline bool mxr_scene_targets(MxrLedger *s,const MxrTarget *t,unsigned n)
{
    if (!t||!(n==4||n==6)) return false;
    unsigned roles=0,hud=5,wipe=5;
    for (unsigned i=0;i<n;++i) {
        if (!mxr_target(s,t+i)) return false;
        const unsigned role=1u<<(unsigned)t[i].role;
        if (roles&role) return false;
        roles|=role;
        if (t[i].role==MXR_HUD) hud=t[i].selector;
        if (t[i].role==MXR_WIPE) wipe=t[i].selector;
        for (unsigned j=0;j<i;++j)
            if (t[i].color.slot==t[j].color.slot||t[i].zeta.slot==t[j].zeta.slot||
                t[i].color.slot==t[j].zeta.slot||t[i].zeta.slot==t[j].color.slot)
                return false;
    }
    return roles==(n==4?0x0fu:0x3fu)&&hud==wipe;
}
static inline bool mxr_begin_submit(MxrLedger *s,uint64_t *serial)
{
    if (!s||!s->initialized||!serial||s->issued==UINT64_MAX) return false;
    *serial=++s->issued;return true;
}
static inline bool mxr_access(MxrLedger *s,MxrHandle h,MxrAccess next,uint64_t serial)
{
    MxrEntry *e=mxr_get(s,h);
    if (!e||e->retiring||serial!=s->issued||serial<=s->completed||
        (next!=MXR_GPU_READ&&next!=MXR_GPU_WRITE)) return false;
    if (e->last_access!=next&&!s->transition(s->ctx,&e->p,e->last_access,next,serial))
        return false;
    e->last_access=next;e->last_use=serial;return true;
}
/* Owner commands must pass the active render target to reject write/read
 * feedback; policy never infers actual backbuffer identity from a display index. */
static inline bool mxr_sample(MxrLedger *s,MxrHandle sampled,const MxrTarget *active,uint64_t serial)
{
    MxrEntry *e=mxr_get(s,sampled);
    if (!e||(e->kind!=MXR_COLOR&&e->kind!=MXR_ATLAS&&e->kind!=MXR_PALETTE)||
        !mxr_target(s,active)||sampled.slot==active->color.slot||
        sampled.slot==active->zeta.slot) return false;
    return mxr_access(s,sampled,MXR_GPU_READ,serial);
}
/* Return old planes to real allocator only after owner supplies proven
 * monotonic contiguous completion and, for scanout, correct actual release. */
static inline bool mxr_complete(MxrLedger *s,uint64_t completed)
{
    if (!s||!s->initialized||completed<s->completed||completed>s->issued||
        !s->completion(s->ctx,completed)) return false;
    s->completed=completed;return true;
}
static inline bool mxr_retire(MxrLedger *s,MxrHandle h)
{
    MxrEntry *e=mxr_get(s,h);
    if (!e||e->retiring) return false;
    e->retiring=true;return true;
}
static inline bool mxr_take_released(MxrLedger *s,MxrHandle h,
    bool actual_external_release,MxrPlane *to_native_allocator)
{
    MxrEntry *e=mxr_get(s,h);
    if (!e||!to_native_allocator||!e->retiring||
        (e->external_reader&&!actual_external_release)||e->last_use>s->completed)
        return false;
    *to_native_allocator=e->p;
    s->managed_bytes-=e->p.allocation_bytes;
    memset(e,0,sizeof *e);return true;
}
#endif
