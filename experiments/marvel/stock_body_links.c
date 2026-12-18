#include "stock_body_links.h"
#include <limits.h>
#include <math.h>

static bool i4(float f)
{
    return isfinite(f)&&(double)f>=INT32_MIN&&(double)f<=INT32_MAX;
}
static bool contains(MarvelRingRect rect,MarvelRingPoint parent,MarvelRingPoint child)
{
    /* OffsetExt first truncates the parent axes and Contains converts
     * the child's actual XY to a Point, with exclusive far edges. */
    const int64_t left=(int64_t)rect.x+(int)parent.x-2;
    const int64_t top=(int64_t)rect.y+(int)parent.y-2;
    const int64_t right=left+rect.w+4,bottom=top+rect.h+4;
    const int x=(int)child.x,y=(int)child.y;
    return left<=x&&x<right&&top<=y&&y<bottom;
}

bool marvel_stock_body_link_tick(const MarvelStockBodyLinkOps *o,const MarvelSoloBody *p)
{
    if (!o||!p||!o->count||!o->at||!o->parent_playfield_type||!o->mark_child_fallthrough||
        !o->move_child_then_store_delta||!o->remove_child_and_reset_link)
        return false;
    if (!p->enabled) return true;
    unsigned parent_type;
    if (!o->parent_playfield_type(o->ctx,p,&parent_type)) return false;
    const MarvelRingPoint d={p->p.x-p->previous.x,p->p.y-p->previous.y,p->p.z-p->previous.z};
    for (size_t i=0;i<o->count(o->ctx,p);++i) {
        MarvelStockBodyLink v={0};
        if (!o->at(o->ctx,p,i,&v)||!v.identity||!v.body) return false;
        if ((parent_type&8u)&&v.body->fall_through) {
            if (!o->mark_child_fallthrough(o->ctx,v.identity)) return false;
            continue;
        }
        if (!v.fallthrough_link) {
            const MarvelRingPoint before=v.body->p;
            const MarvelRingPoint after={before.x+d.x,before.y+d.y,before.z+d.z};
            if (!v.motion||!o->move_child_then_store_delta(o->ctx,v.identity,after,d)) return false;
            marvel_stock_rigid_body_note_position(v.motion,before,after);
        }
    }

    if (!i4(p->p.x)||!i4(p->p.y)) return false;
    for (size_t i=o->count(o->ctx,p);i>0;--i) {
        MarvelStockBodyLink v={0};
        if (!o->at(o->ctx,p,i-1,&v)||!v.identity||!v.body||!i4(v.body->p.x)||!i4(v.body->p.y))
            return false;
        /* The source's earlier active-owner temporary is overwritten:
         * a network body uses current linker nullness; local uses actual
         * permanent flag and pre-inflated parent geometry. */
        const bool detach=v.owner_is_network_object?!v.has_link_parent:
                                                       !v.permanent&&!contains(p->box,p->p,v.body->p);
        if (detach&&!o->remove_child_and_reset_link(o->ctx,p,v.identity)) return false;
    }
    return true;
}
bool marvel_stock_body_link_sync(const MarvelStockBodyLinkOps *o,const MarvelSoloBody *p,bool has_parent)
{
    if (!o||!p||!o->publish_linked_position_if_same_body) return false;
    return (p->mask&MARVEL_BODY_PLAYFIELD)||!p->enabled||!has_parent||
           o->publish_linked_position_if_same_body(o->ctx,p);
}

bool marvel_stock_visual_link_update(const MarvelStockVisualLinkOps *o,MarvelRingPoint *prior,bool *dirty)
{
    if (!o||!prior||!dirty||!o->active_dirty_parent||!o->parent_child_position||
        !o->read_position||!o->write_position||!o->child_dirty)
        return false;
    *dirty=false;
    if (!o->active_dirty_parent(o->ctx)) return true;
    MarvelRingPoint attach, pos;
    if (!o->parent_child_position(o->ctx,&attach)||!o->read_position(o->ctx,&pos)) return false;
    pos.x+=attach.x-prior->x;
    pos.y+=attach.y-prior->y;
    pos.z+=attach.z-prior->z;
    if (!o->write_position(o->ctx,pos)) return false;
    *prior=attach;
    *dirty=o->child_dirty(o->ctx);
    return true;
}
