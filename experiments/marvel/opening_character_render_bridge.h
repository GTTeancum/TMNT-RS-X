#ifndef OPENING_CHARACTER_RENDER_BRIDGE_H
#define OPENING_CHARACTER_RENDER_BRIDGE_H
#include "opening_scene_submit.h"

enum { MOR_LIMIT_COMPONENTS=128 };
typedef enum { MOR_CHARACTER,MOR_PLAYER } MorClass;
typedef struct {
    uintptr_t owner; uint64_t epoch; MorClass class_id;
    bool noneditor,should_render_animator,on_screen,primary_visible_and_rendered;
    bool scene_bound,is_3d,equipment_front,should_render_shadow,primary_shadow_gate;
    unsigned orientation,cheat8; float normal_rank,flat_rank; int32_t owner_variant;
    uintptr_t trail,main_overlay,gear,primary_shadow,gear_shadow;
} MorRead;
typedef struct {
    uintptr_t object,owner,animator,own_flash;
    bool overlay,visible,custom_rendered,tinted,own_flash_active;
    float priority_offset;
} MorComponent;
typedef struct {
    uintptr_t owner; uint64_t epoch; bool admitted,body_admitted; MorClass class_id;
    float normal_rank;
} MorTicket;
typedef enum {
    MOR_PLAYER_SWAP_TRAIL,MOR_CHARACTER_TRAIL,MOR_ACTOR_FSM_RENDER,
    MOR_CHARACTER_OWN_FLASH,MOR_CHARACTER_CUSTOM_OVERLAY,
    MOR_CHARACTER_ARMOR_HUD,MOR_PLAYER_SWAP_IN
} MorHook;
typedef struct {
    void *ctx;
    bool (*read_character)(void *,uintptr_t,MorRead *);
    bool (*read_component)(void *,uintptr_t,MorComponent *);
    bool (*component_count)(void *,uintptr_t,size_t *);
    bool (*component_at)(void *,uintptr_t,size_t,uintptr_t *);
    /* No alternate implementation implied for unknown virtual hooks. For
     * OWN_FLASH object=0 means body, nonzero is actual plain overlay animator. */
    bool (*hook)(void *,MorHook,uintptr_t owner,uintptr_t object,float rank);
    bool (*set_variant)(void *,uintptr_t animator,int32_t variant);
    bool (*set_custom_rendered)(void *,uintptr_t component,bool);
    bool (*animator_render)(void *,uintptr_t animator,float rank);
    bool (*flash_render)(void *,uintptr_t flash,uintptr_t animator,float rank);
    bool (*other_component_render)(void *,uintptr_t component,float owner_rank);
} MorOps;
static inline bool mor_read(const MorOps *o,uintptr_t id,uint64_t epoch,MorRead *c)
{
    return o&&o->read_character&&id&&epoch&&o->read_character(o->ctx,id,c)&&
        c->owner==id&&c->epoch==epoch&&c->noneditor&&
        (c->class_id==MOR_CHARACTER||c->class_id==MOR_PLAYER)&&
        isfinite(c->normal_rank)&&isfinite(c->flat_rank);
}
static inline bool mor_component(const MorOps *o,uintptr_t owner,uintptr_t id,MorComponent *c)
{
    return o->read_component&&id&&o->read_component(o->ctx,id,c)&&c->object==id&&c->owner==owner;
}
static inline bool mor_overlay_render(const MorOps *o,const MorRead *own,
    const MorComponent *part,bool explicit_rank)
{
    if (!part->overlay||!part->animator) return false;
    if (!part->visible||(!explicit_rank&&part->custom_rendered)) return true;
    float z=explicit_rank?own->normal_rank:own->normal_rank+part->priority_offset;
    if (!isfinite(z)||own->owner_variant<0||!o->set_variant||
        !o->set_variant(o->ctx,part->animator,own->owner_variant)) return false;
    if (part->tinted&&part->own_flash_active)
        return part->own_flash&&o->flash_render&&o->flash_render(o->ctx,part->own_flash,part->animator,z);
    return o->animator_render&&o->animator_render(o->ctx,part->animator,z);
}
static inline bool mor_gear(const MorOps *o,const MorRead *c)
{
    if (!c->gear) return true;
    MorComponent p;
    return mor_component(o,c->owner,c->gear,&p)&&mor_overlay_render(o,c,&p,true);
}
/* Reuse MosOps.actor_before_primary; pass ticket.body_admitted into genuine
 * sample_body rather than applying a camera visibility cull. */
static inline bool mor_before(const MorOps *o,uintptr_t owner,uint64_t epoch,
    float queue_rank,MorTicket *ticket)
{
    MorRead c;
    if (!ticket||!mor_read(o,owner,epoch,&c)||!o->hook||queue_rank!=c.normal_rank)
        return false;
    bool admit=!(c.class_id==MOR_PLAYER&&c.cheat8>=3);
    *ticket=(MorTicket){owner,epoch,admit,admit&&c.should_render_animator&&
        (!c.scene_bound||!c.is_3d||c.orientation==0),c.class_id,c.normal_rank};
    if (!admit) return true;
    if (c.class_id==MOR_PLAYER&&!o->hook(o->ctx,MOR_PLAYER_SWAP_TRAIL,owner,0,c.normal_rank))
        return false;
    if (!c.should_render_animator) return true;
    if (c.trail&&!o->hook(o->ctx,MOR_CHARACTER_TRAIL,owner,c.trail,c.normal_rank)) return false;
    if (!c.equipment_front&&c.on_screen&&c.primary_visible_and_rendered&&!mor_gear(o,&c))
        return false;
    return true;
}
/* Must be called after either successful or skipped body. One distinct owner
 * and queue entry per ticket; not called after failed body/scene poison. */
static inline bool mor_after(const MorOps *o,const MorTicket *ticket)
{
    if (!o||!ticket||!ticket->owner||!ticket->epoch||!o->hook) return false;
    if (!ticket->admitted) return true;
    const uintptr_t id=ticket->owner; const float z=ticket->normal_rank;
    if (!o->hook(o->ctx,MOR_ACTOR_FSM_RENDER,id,0,z)) return false;
    MorRead c;
    if (!mor_read(o,id,ticket->epoch,&c)||c.class_id!=ticket->class_id||c.normal_rank!=z)
        return false;
    if (c.should_render_animator&&c.on_screen&&c.primary_visible_and_rendered) {
        if (!o->hook(o->ctx,MOR_CHARACTER_OWN_FLASH,id,0,z)||
            !o->hook(o->ctx,MOR_CHARACTER_CUSTOM_OVERLAY,id,0,z)) return false;
        if (!mor_read(o,id,ticket->epoch,&c)||c.normal_rank!=z) return false;
        if (c.equipment_front&&!mor_gear(o,&c)) return false;
        size_t n;
        if (!o->component_count||!o->component_at||!o->component_count(o->ctx,id,&n)||
            n>MOR_LIMIT_COMPONENTS) return false;
        for (size_t i=0;i<n;++i) {
            uintptr_t part; MorComponent d;
            if (!o->component_at(o->ctx,id,i,&part)||!mor_component(o,id,part,&d)) return false;
            if (d.overlay) {
                if (!mor_read(o,id,ticket->epoch,&c)||c.normal_rank!=z||
                    !mor_overlay_render(o,&c,&d,false)) return false;
            } else if (!o->other_component_render||!o->other_component_render(o->ctx,part,z))
                return false;
        }
        if (!mor_read(o,id,ticket->epoch,&c)||c.normal_rank!=z) return false;
        if (c.main_overlay) {
            MorComponent p;
            if (!mor_component(o,id,c.main_overlay,&p)||!p.overlay||!p.animator) return false;
            if (p.visible) {
                if (!o->set_variant||!o->set_custom_rendered||c.owner_variant<0||
                    !o->set_variant(o->ctx,p.animator,c.owner_variant)||
                    !o->set_custom_rendered(o->ctx,p.object,false)||
                    !o->hook(o->ctx,MOR_CHARACTER_OWN_FLASH,id,p.animator,z))
                    return false;
            }
        }
        if (!o->hook(o->ctx,MOR_CHARACTER_ARMOR_HUD,id,0,z)) return false;
    }
    return ticket->class_id!=MOR_PLAYER||o->hook(o->ctx,MOR_PLAYER_SWAP_IN,id,0,z);
}
typedef struct {
    uintptr_t owner,part[2],gear_component; uint64_t epoch;
    unsigned n; float flat_rank;
} MorShadowOrder;
/* Source order only for mask pass, not ordinary RenderFlat. Preserve actual
 * rank, no invented shadow silhouette/emitter. Recheck equipment visibility
 * after primary pass when actual renderer can alter its component state. */
static inline bool mor_shadow_order(const MorOps *o,uintptr_t id,uint64_t epoch,MorShadowOrder *out)
{
    MorRead c;
    if (!out||!mor_read(o,id,epoch,&c)) return false;
    *out=(MorShadowOrder){.owner=id,.epoch=epoch,.flat_rank=c.flat_rank};
    if (!c.on_screen||!c.should_render_shadow||!c.primary_shadow_gate) return true;
    if (!c.primary_shadow) return false;
    out->part[out->n++]=c.primary_shadow;
    if (c.gear_shadow) {
        MorComponent p;
        if (!mor_component(o,id,c.gear,&p)||!p.overlay||!p.animator) return false;
        if (p.visible) {
            if (c.gear_shadow==c.primary_shadow) return false;
            out->part[out->n++]=c.gear_shadow;out->gear_component=c.gear;
        }
    }
    return true;
}
typedef bool (*MorFloorCopy)(void *,uintptr_t primary,uintptr_t equipment);
typedef bool (*MorBlobView)(void *,uintptr_t real_renderer,uint64_t,float,McsAnimatorView *);
static inline bool mor_shadow_blob(const MorOps *o,const MorShadowOrder *q,unsigned i,
    MorFloorCopy copy,MorBlobView sample,void *ctx,McsAnimatorView *v)
{
    if (!q||!v||!sample||i>=q->n||q->n>2||!q->part[i]) return false;
    if (i) {
        MorComponent p;
        if (!o||!mor_component(o,q->owner,q->gear_component,&p)||!p.overlay) return false;
        /* No equipment state changes expected from ordinary blob sampling.
         * Reject an invalidated plan rather than setting FloorHeight blindly. */
        if (!p.visible||!copy||!copy(ctx,q->part[0],q->part[1])) return false;
    }
    return sample(ctx,q->part[i],q->epoch,q->flat_rank,v)&&
        v->role==MCS_SHADOW_BLOB&&v->sampled_epoch==q->epoch&&v->priority==q->flat_rank;
}
static inline bool mor_flat_body(const MorRead *c)
{
    return c&&c->should_render_animator&&c->scene_bound&&c->is_3d&&c->orientation==1;
}
/* Authoritative setter/tick helper only. Direct plain placement uses actual
 * OverlayAnimationOffset, direct gear zero, component PostTick its own Offset. */
static inline bool mor_anchor(McsWorld owner,McsWorld anim,McsWorld extra,float *x,float *y)
{
    if (!x||!y) return false;
    const float px=(owner.x+anim.x)+extra.x;
    const float py=(owner.y+anim.y)+extra.y;
    const float pz=(owner.z+anim.z)+extra.z;
    const float screen_y=py-pz;
    if (!isfinite(px)||!isfinite(screen_y)) return false;
    *x=px;*y=screen_y;return true;
}
#endif
