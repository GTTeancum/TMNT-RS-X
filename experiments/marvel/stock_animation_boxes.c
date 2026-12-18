#include "stock_animation_boxes.h"

static const MarvelStockAnimFrameRecord *live_frame(const MarvelStockLiveAnimatorView *v)
{
    if (!v->catalog||!v->animator||!v->animator->has_data) return NULL;
    return marvel_stock_animation_frame(v->catalog,v->animator->clip,v->animator->frame);
}

static MarvelStockAnimRange box_range(const MarvelStockLiveAnimatorView *v,bool attack)
{
    const MarvelStockAnimFrameRecord *f=live_frame(v);
    return !f?(MarvelStockAnimRange){0}:attack?f->attack:f->defender;
}
static MarvelStockFrameBoxKind kind(MarvelCookedBytes n)
{
    if (marvel_cooked_string_equals(n,"ShieldBox")) return MARVEL_FRAME_BOX_SHIELD;
    if (marvel_cooked_string_equals(n,"BodyShieldBox")) return MARVEL_FRAME_BOX_BODY_SHIELD;
    if (marvel_cooked_string_equals(n,"DodgeBox")) return MARVEL_FRAME_BOX_DODGE;
    if (marvel_cooked_string_equals(n,"InstantKO")) return MARVEL_FRAME_BOX_INSTANT_KO;
    if (marvel_cooked_string_equals(n,"BodyAttackBox")) return MARVEL_FRAME_BOX_BODY_ATTACK;
    if (marvel_cooked_string_equals(n,"GrabBox")) return MARVEL_FRAME_BOX_GRAB;
    return MARVEL_FRAME_BOX_NORMAL;
}

static unsigned collision_flags(const MarvelStockCharacterBoxes *b,bool attack)
{
    if (!attack) return b->owner_kind==MARVEL_BOX_PLAYER?2u:4u;
    return b->owner_kind==MARVEL_BOX_PLAYER?(b->thrown_by_opponent?130u:132u):
                                            (b->thrown_by_opponent?132u:2u);
}

size_t marvel_stock_animation_box_count(const MarvelStockCharacterBoxes *b,bool attack)
{
    if (!b) return 0;
    const size_t body=box_range(&b->main,attack).count;
    return body+((b->equipment_present&&b->equipment_visible&&(attack||b->equipment_vulnerable))?
                box_range(&b->overlay,attack).count:0);
}

bool marvel_stock_animation_box(const MarvelStockCharacterBoxes *b,bool attack,size_t index,
                                MarvelStockAuthoredBox *out)
{
    if (!b||!out) return false;
    const MarvelStockLiveAnimatorView *v=&b->main;
    MarvelStockAnimRange range=box_range(v,attack);
    if (index>=range.count) {
        index-=range.count;
        v=&b->overlay;range=b->equipment_present?box_range(v,attack):(MarvelStockAnimRange){0};
    }
    *out=(MarvelStockAuthoredBox){0};
    if (index>=range.count) return true;
    const MarvelStockAnimBox *xs=attack?v->catalog->attack:v->catalog->defender;
    const MarvelStockAnimBox raw=xs[range.offset+index];
    const MarvelStockRect ri={raw.rect.x,raw.rect.y,raw.rect.w,raw.rect.h};
    if (!marvel_stock_box_transform(ri,v->transform,&out->rect)) return false;
    out->exists=true;
    out->name=raw.name;
    out->kind=kind(raw.name);
    /* The mask that chooses CollisionManager's victim cache is distinct
     * from the named frame box tag used by shield/body/grab handlers. */
    out->target_flags=collision_flags(b,attack);
    return true;
}

bool marvel_stock_animation_live_attack(const MarvelStockCharacterBoxes *b,size_t index,
                                         MarvelLiveAttackBox *out,MarvelStockDepth *d)
{
    MarvelStockAuthoredBox a;
    if (!out||!d||!marvel_stock_animation_box(b,true,index,&a)) return false;
    uintptr_t handle=0;
    *d=(MarvelStockDepth){0};
    if (a.exists) {
        if (b->owner_kind==MARVEL_BOX_ENEMY&&b->death_explosion_body_attack_in_ko) {
            handle=b->body_damage;
            *d=b->body_depth;
        } else if (b->can_do_damage&&b->can_currently_do_damage) {
            if (a.kind==MARVEL_FRAME_BOX_BODY_ATTACK) {handle=b->body_damage;*d=b->body_depth;}
            else if (a.kind==MARVEL_FRAME_BOX_GRAB) {handle=b->grab_damage;*d=b->grab_depth;}
            else {handle=b->normal_damage;*d=b->normal_depth;}
        }
    }
    *out=(MarvelLiveAttackBox){.box=a.rect,.target_flags=a.target_flags,
                                .damage_present=handle!=0,.damage_handle=handle};
    return true;
}
