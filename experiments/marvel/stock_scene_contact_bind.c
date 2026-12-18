#include "stock_scene_contact_bind.h"
#include <limits.h>
#include <math.h>

static bool actor(MarvelStockContactBind *b,MarvelAttackActor id,MarvelStockContactActor *x)
{
    *x=(MarvelStockContactActor){0};
    if (!id||!b->actor_view(b->world,id,x)) return false;
    x->boxes.main.transform.absolute=true;
    x->boxes.overlay.transform.absolute=true;
    return true;
}
static bool should_process(void *x,MarvelAttackActor id,bool *ok)
{
    MarvelStockContactActor a;
    if (!actor(x,id,&a)) return false;
    *ok=a.should_process;
    return true;
}
static bool skip(void *x,MarvelAttackActor id,bool *on)
{
    MarvelStockContactActor a;
    if (!actor(x,id,&a)) return false;
    *on=a.skip_vulnerability;
    return true;
}
static bool count(void *x,MarvelAttackActor id,bool attack,unsigned *n)
{
    MarvelStockContactActor a;
    if (!actor(x,id,&a)) return false;
    size_t v=marvel_stock_animation_box_count(&a.boxes,attack);
    if (v>UINT_MAX) return false;
    *n=(unsigned)v;
    return true;
}
static bool attacks(void *x,MarvelAttackActor id,unsigned *n)
{
    return count(x,id,true,n);
}
static bool vulnerabilities(void *x,MarvelAttackActor id,unsigned *n)
{
    return count(x,id,false,n);
}
static bool attack_box(void *x,MarvelAttackActor id,unsigned i,MarvelLiveAttackBox *out)
{
    MarvelStockContactActor a;
    MarvelStockDepth d;
    if (!actor(x,id,&a)) return false;
    return marvel_stock_animation_live_attack(&a.boxes,i,out,&d);
}
static bool candidate(void *x,MarvelAttackActor a,const MarvelLiveAttackBox *box,MarvelAttackActor b,bool *out)
{
    MarvelStockContactActor src,dst;
    if (!actor(x,a,&src)||!actor(x,b,&dst)) return false;
    *out=marvel_stock_attack_quadrant_candidate(box->box,src.attack_range_x,src.attack_range_y,
       dst.world_x,dst.world_y,dst.vulnerability_range_x,dst.vulnerability_range_y);
    return true;
}

static bool live_world_attack_depth(const MarvelStockContactActor *a,unsigned i,MarvelStockDepth *out)
{
    const MarvelStockCharacterBoxes *b=&a->boxes;
    MarvelStockAuthoredBox box;
    if (!marvel_stock_animation_box(b,true,i,&box)||!isfinite(a->world_y)) return false;
    uintptr_t handle;
    MarvelStockDepth d;
    if ((b->owner_kind==MARVEL_BOX_ENEMY&&b->death_explosion_body_attack_in_ko)||
        box.kind==MARVEL_FRAME_BOX_BODY_ATTACK) {
        handle=b->body_damage;d=b->body_depth;
    } else if (box.kind==MARVEL_FRAME_BOX_GRAB) {
        handle=b->grab_damage;d=b->grab_depth;
    } else {handle=b->normal_damage;d=b->normal_depth;}
    /* Get3DAttackBoxDepth independently visits current records even if a
     * previous contact interrupted this attacker after its box was cached.
     * Stock base returns the un-offset zero range when none remains. */
    *out=handle?(MarvelStockDepth){a->world_y+d.min,a->world_y+d.max}:(MarvelStockDepth){0};
    return true;
}

static bool intersects(void *x,MarvelAttackActor a,unsigned ai,const MarvelLiveAttackBox *box,
                       MarvelAttackActor b,unsigned bi,bool *out)
{
    *out=false;
    if (a==b||!box->target_flags) return true;
    MarvelStockContactActor src,dst;
    if (!actor(x,a,&src)||!actor(x,b,&dst)) return false;
    if (!src.active||!dst.active||!(box->target_flags&dst.vulnerability_flags)) return true;
    MarvelStockAuthoredBox hit;
    if (!marvel_stock_animation_box(&dst.boxes,false,bi,&hit)) return false;
    if (!hit.exists||marvel_stock_rect_is_empty(hit.rect)) return true;
    MarvelStockDepth d;
    if (!live_world_attack_depth(&src,ai,&d)||!isfinite(dst.world_y)) return false;
    MarvelStockDepth bdepth={dst.world_y+dst.boxes.vulnerability_depth.min,dst.world_y+dst.boxes.vulnerability_depth.max};
    *out=marvel_stock_boxes_intersect(box->box,src.world_y,d,hit.rect,dst.world_y,bdepth);
    return true;
}

static bool attack_hook(void *x,MarvelAttackActor a,MarvelAttackActor b,int *ids,size_t *n,size_t capacity)
{
    MarvelStockContactBind *s=x;
    return s->normal_contact_attacker_hook(s->world,a,b,ids,n,capacity);
}

typedef struct ShieldRead {
    MarvelStockContactBind *bind;
    MarvelAttackActor attacker,defender;
} ShieldRead;

static bool read_shield(void *x,int i,MarvelStockShieldContact *out)
{
    ShieldRead *s=x;
    MarvelStockContactActor a,d;
    MarvelStockAuthoredBox box={0};
    if (!actor(s->bind,s->attacker,&a)||!actor(s->bind,s->defender,&d)||
        (i>=0&&!marvel_stock_animation_box(&d.boxes,false,(size_t)i,&box)))
        return false;
    *out=(MarvelStockShieldContact){
        .has_body_shield=d.has_body_shield,.has_box_record=box.exists,.actual_box_type=box.kind,
        .owner_animator_present=a.animated,.owner_is_character=a.character,.owner_grounded=a.grounded,
        .owner_facing_right=a.facing_right,.defender_facing_right=d.facing_right,
        .owner_world_x=a.world_x,.defender_world_x=d.world_x,.owner_actual_x_speed=a.x_speed
    };
    return true;
}

static bool defender_hook(void *x,MarvelAttackActor b,uintptr_t actual,int *ids,size_t *n,size_t capacity,bool *dodged)
{
    MarvelStockContactBind *s=x;
    MarvelStockContactActor dst;
    ShieldRead c={.bind=s,.defender=b};
    bool ext;
    if (*n>capacity||!actor(s,b,&dst)||!s->source_damage_owner(s->world,actual,&c.attacker,&ext))
        return false;
    return marvel_stock_filter_defender_contacts(ext,dst.shield_setup,ids,*n,read_shield,&c,dodged);
}

static bool apply(void *x,MarvelAttackActor a,unsigned ai,const MarvelLiveAttackBox *box,
                  MarvelAttackActor b,int bi,bool dodged)
{
    MarvelStockContactBind *s=x;
    if (dodged) return s->victim_apply_dodge(s->world,b,a,ai,box->damage_handle,bi);
    if (bi<0) return true;
    MarvelStockContactActor dst;
    MarvelStockAuthoredBox latest;
    uintptr_t result=0;
    if (!actor(s,b,&dst)||!marvel_stock_animation_box(&dst.boxes,false,(size_t)bi,&latest))
        return false;
    latest.target_flags=dst.vulnerability_flags;
    /* It may be empty now. ApplyAttack sees the real re-read (including
     * empty rect), not an old box from the collector. */
    return s->victim_apply_normal(s->world,b,a,ai,bi,box->damage_handle,latest,&result)&&
           s->attacker_result(s->world,a,result,ai,bi);
}

bool marvel_stock_scene_contact_ops(const MarvelStockContactBind *b,MarvelStockAttackOps *out)
{
    if (!b||!out||!b->actor_view||!b->normal_contact_attacker_hook||!b->source_damage_owner||
        !b->victim_apply_normal||!b->attacker_result||!b->victim_apply_dodge)
        return false;
    *out=(MarvelStockAttackOps){
        .should_process=should_process,.skip_vulnerability=skip,.attack_count=attacks,.attack_read=attack_box,
        .candidate=candidate,.vulnerability_count=vulnerabilities,.intersects_one=intersects,
        .attacker_contact_hook=attack_hook,.defender_contact_hook=defender_hook,.apply=apply
    };
    return true;
}


static bool enqueue_body(void *x,MarvelAttackActor id,bool *present,bool *enabled)
{
    MarvelStockContactBind *s=x;
    MarvelBodyPairItem *body=NULL;
    if (!s->actual_main_body(s->world,id,&body)||(body&&!body->body))
        return false;
    *present=body!=NULL;
    *enabled=body&&body->body->enabled;
    /* UpdateAttackCache adds the real body to the following physical
     * batch even when it is disabled, not InvalidateRigidBody. */
    return !body||marvel_stock_body_enqueue_from_attack_cache(s->next_physical_pending,body);
}

static bool live_flags(void *x,MarvelAttackActor id,MarvelAttackInvalidation *out)
{
    MarvelStockContactActor a;
    if (!actor(x,id,&a)) return false;
    *out=(MarvelAttackInvalidation){.actual_object=id,.active=a.active,.authority=a.authority,
      .type_can_use_default_boxes=a.has_dynamic_boxes};
    if (a.has_dynamic_boxes) {
        out->attack_flags=a.attack_default_flags;
        out->vulnerability_flags=a.vulnerability_flags;
        return true;
    }
    for (size_t i=0;i<marvel_stock_animation_box_count(&a.boxes,false);++i) {
        out->vulnerability_flags|=a.vulnerability_flags;
        if (!out->vulnerability_has_nonempty) {
            MarvelStockAuthoredBox b;
            if (!marvel_stock_animation_box(&a.boxes,false,i,&b)) return false;
            out->vulnerability_has_nonempty=b.exists&&!marvel_stock_rect_is_empty(b.rect);
        }
    }
    for (size_t i=0;i<marvel_stock_animation_box_count(&a.boxes,true);++i) {
        out->attack_flags|=a.attack_default_flags;
        if (!out->attack_has_nonempty) {
            MarvelStockAuthoredBox b;
            if (!marvel_stock_animation_box(&a.boxes,true,i,&b)) return false;
            out->attack_has_nonempty=b.exists&&!marvel_stock_rect_is_empty(b.rect);
        }
    }
    return true;
}

bool marvel_stock_scene_contact_drain(MarvelStockContactBind *s,MarvelStockAttackDrainOps *out)
{
    if (!s||!out||!s->actor_view||!s->actual_main_body||!s->next_physical_pending) return false;
    *out=(MarvelStockAttackDrainOps){.ctx=s,.read_and_enqueue_live_body=enqueue_body,
                                     .read_live_attack_flags=live_flags};
    return true;
}
