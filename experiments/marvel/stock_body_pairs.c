#include "stock_body_pairs.h"
#include <limits.h>
#include <math.h>
#include <string.h>

#define PAIR_PLAYFIELD 1u
#define PAIR_ONE_WAY 8u

static bool list_ok(const MarvelBodyPairList *l)
{
    return l&&l->count<=l->capacity&&(!l->capacity||l->item);
}
static bool cache_ok(const MarvelBodyPairCache *c)
{
    if (!c||!list_ok(&c->active)||!list_ok(&c->needs_test)) return false;
    for (size_t i=0;i<MARVEL_BODY_PAIR_KNOWN_BITS;++i)
        if (!list_ok(&c->bucket[i])) return false;
    return true;
}
static size_t index_of(const MarvelBodyPairList *l,MarvelBodyPairItem *a)
{
    for (size_t i=0;i<l->count;++i) if (l->item[i]==a) return i;
    return l->count;
}
static void erase(MarvelBodyPairList *l,MarvelBodyPairItem *a)
{
    const size_t i=index_of(l,a);
    if (i==l->count) return;
    --l->count;
    memmove(l->item+i,l->item+i+1,(l->count-i)*sizeof *l->item);
}
static bool ordered_add(MarvelBodyPairList *l,MarvelBodyPairItem *a,bool front)
{
    if (front) erase(l,a);
    else if (index_of(l,a)!=l->count) return true;
    if (l->count==l->capacity) return false;
    if (front) {
        memmove(l->item+1,l->item,l->count*sizeof *l->item);
        l->item[0]=a;
    } else l->item[l->count]=a;
    ++l->count;
    return true;
}

bool marvel_stock_body_update_cache(MarvelBodyPairCache *c,MarvelBodyPairItem *const *invalidated,
                                    size_t count,const MarvelBodyPairOps *ops,void *ctx)
{
    if (!cache_ok(c)||!ops||(count&&!invalidated)) return false;
    for (size_t i=0;i<count;++i) {
        MarvelBodyPairItem *a=invalidated[i];
        if (!a||!a->body) return false;
        if (a->body->enabled&&a->owner&&a->owner_in_active_scene) {
            /* Enum also has NONE and ALL keys; manager traverses 13 bit
             * indices, but no registered key exists for bits 11 or 12. */
            if (a->body->type&((1u<<11)|(1u<<12))) return false;
            if (!ordered_add(&c->active,a,a->links_collided_objects)) return false;
            if (a->body->mask&&!ordered_add(&c->needs_test,a,a->links_collided_objects)) return false;
            for (unsigned k=0;k<MARVEL_BODY_PAIR_KNOWN_BITS;++k)
                if ((a->body->type&(1u<<k))&&!ordered_add(&c->bucket[k],a,false)) return false;
        } else {
            if (a->has_linked_children&&(!ops->cleanup_children||!ops->cleanup_children(ctx,a)))
                return false;
            erase(&c->active,a);
            for (size_t k=0;k<MARVEL_BODY_PAIR_KNOWN_BITS;++k) erase(&c->bucket[k],a);
            /* Stock never removes it from needs_test here; live enabled and
             * mask are checked at the later test, even for stale members. */
        }
    }
    return true;
}
static bool finite_xyz(MarvelRingPoint p)
{
    return isfinite(p.x)&&isfinite(p.y)&&isfinite(p.z);
}
static bool rect_ok(MarvelRingRect r)
{
    return r.w>=0&&r.h>=0;
}
static bool coord(float p,int *out)
{
    if (!isfinite(p)||(double)p<INT32_MIN||(double)p>INT32_MAX) return false;
    const int32_t n=(int32_t)p; /* conv.i4 truncates toward zero first */
    *out=n>=0?n/256:(int)(-((-(int64_t)n+255)/256));
    return true;
}
static bool quadrant(MarvelBodyPairItem *a,MarvelRingPoint p,MarvelRingRect r,int out[2],
                     const MarvelBodyPairOps *ops,void *ctx)
{
    if (!rect_ok(r)) return false;
    if (ops->read_cached_quadrant) return ops->read_cached_quadrant(ctx,a,out);
    return a->fixed_collision_box&&
           coord(p.x+(float)r.x+(float)(r.w/2),out)&&
           coord(p.y+(float)r.y+(float)(r.h/2),out+1);
}
static bool in_near_quadrants(const int a[2],const int b[2],MarvelRingRect ar,MarvelRingRect br)
{
    const int64_t qw=((int64_t)ar.w+br.w)/256+1,qh=((int64_t)ar.h+br.h)/256+1;
    const int64_t dx=(int64_t)a[0]-b[0],dy=(int64_t)a[1]-b[1];
    return dx>=-qw&&dx<=qw&&dy>=-qh&&dy<=qh;
}
static float min_depth(float a,float aw,float b,float bw)
{
    const float ah=aw/2.0f,bh=bw/2.0f;
    const float dx=(a+ah)-(b+bh),span=fabsf(ah)+fabsf(bh);
    if (!(fabsf(dx)<span)) return 0.0f;
    return dx>0.0f?span-dx:-span-dx;
}
typedef struct Depth { float x,y; } Depth;
static Depth overlap(MarvelRingPoint a,MarvelRingRect ar,MarvelRingPoint b,MarvelRingRect br)
{
    const float dx=min_depth(a.x+(float)ar.x,(float)ar.w,b.x+(float)br.x,(float)br.w);
    const float dy=min_depth(a.y+(float)ar.y,(float)ar.h,b.y+(float)br.y,(float)br.h);
    return dx!=0.0f&&dy!=0.0f?(Depth){dx,dy}:(Depth){0,0};
}
static int sign(float x) { return (x>0.0f)-(x<0.0f); }

static bool solve(MarvelBodyPairItem *a,MarvelBodyPairItem *b,MarvelRingPoint *work,
                  MarvelRingPoint move,bool y,const MarvelBodyPairOps *ops,void *ctx,
                  MarvelBodyPairStats *stats,bool *solved)
{
    MarvelSoloBody *p=a->body,*other=b->body;
    *solved=false;
    if (!(other->type&PAIR_PLAYFIELD)||!(p->collide_with_tiles&b->playfield_type))
        return true;
    /* Floor-through direction/link propagation uses its own sided history.
     * Active attachments are external to this conservative branch. */
    if ((b->playfield_type&PAIR_ONE_WAY)||a->link_parent||b->link_parent||
        a->has_linked_children||b->has_linked_children||b->links_collided_objects||
        a->fallthrough_link||b->fallthrough_link||!rect_ok(p->box)||!rect_ok(other->box)||
        !finite_xyz(other->p)||!finite_xyz(other->previous))
        return false;
    const Depth dep=overlap(*work,p->box,other->p,other->box);
    if (!dep.x||!dep.y) return true;
    const float bdx=other->p.x-other->previous.x,bdy=other->p.y-other->previous.y;
    if (y) {
        if (fabsf(dep.x)<fabsf(bdx)||b->disable_repulse_y) return true;
        work->y+=dep.y;
        if (fabsf(dep.y)>fabsf(p->terrain_collision.y)||dep.y<0.0f)
            p->terrain_collision.y=dep.y;
    } else {
        if ((a->playfield_type&&move.x==0.0f)||fabsf(dep.y)<fabsf(bdy)||b->disable_repulse_x)
            return true;
        work->x+=dep.x;
        if (fabsf(dep.x)>fabsf(p->terrain_collision.x)) p->terrain_collision.x=dep.x;
    }
    *solved=true;
    if (!a->owner) return true;
    ++stats->solved_with_owner;
    if (!ops->has_collided||!ops->has_collided(ctx,a,b)) return false;
    a->pushed_against=b;
    /* Read again after the source callback before the optional carry. */
    if (!a->link_parent&&!a->link_ignore) {
        if (!y&&p->terrain_collision.x!=0.0f&&
            sign(p->terrain_collision.x)==sign(other->p.x-other->previous.x))
            work->x+=other->p.x-other->previous.x;
        else if (y&&p->terrain_collision.y!=0.0f&&
                 sign(p->terrain_collision.y)==sign(other->p.y-other->previous.y))
            work->y+=other->p.y-other->previous.y;
    }
    return !a->link_parent&&!b->link_parent; /* an unmodeled custom receipt cannot grow links */
}

bool marvel_stock_body_pairs(const MarvelBodyPairCache *c,const MarvelBodyPairOps *ops,void *ctx,
                            MarvelBodyPairStats *stats)
{
    if (!cache_ok(c)||!ops||!stats) return false;
    *stats=(MarvelBodyPairStats){0};
    for (size_t i=0;i<c->needs_test.count;++i) {
        MarvelBodyPairItem *a=c->needs_test.item[i];
        if (!a) continue;
        MarvelSoloBody *p=a->body;
        if (!p) return false;
        const unsigned mask=p->mask;
        if (!p->enabled||!mask) continue;

        const MarvelRingRect rect=p->box;
        MarvelRingPoint search=p->p,work=p->previous;
        if (!finite_xyz(search)||!finite_xyz(work)) return false;
        MarvelRingPoint move={search.x-work.x,search.y-work.y,search.z-work.z};
        int qa[2];
        if (!finite_xyz(move)||!quadrant(a,search,rect,qa,ops,ctx)) return false;

        for (unsigned axis=0;axis<2;++axis) {
            const bool on_y=axis==0;
            if (on_y) work.y+=move.y;
            else work.x+=move.x;
            for (unsigned bit=0;bit<MARVEL_BODY_PAIR_KNOWN_BITS;++bit) {
                if (!(mask&(1u<<bit))) continue;
                const MarvelBodyPairList *list=&c->bucket[bit];
                for (size_t j=0;j<list->count;++j) {
                    MarvelBodyPairItem *b=list->item[j];
                    if (!b) continue;
                    MarvelSoloBody *other=b->body;
                    if (!other) return false;
                    const unsigned type=other->type;
                    if (!other->enabled||!type||other==p) continue;
                    const MarvelRingRect br=other->box;
                    const MarvelRingPoint bp=other->p;
                    int qb[2];
                    if (!finite_xyz(bp)||!quadrant(b,bp,br,qb,ops,ctx)) return false;
                    if (!in_near_quadrants(qa,qb,rect,br)||!(mask&type)) continue;
                    ++stats->tested;
                    const Depth d=overlap(search,rect,bp,br);
                    if (!d.x||!d.y) continue;
                    if (a->owner) {
                        bool accepted;
                        if (!ops->on_collision||!ops->on_collision(ctx,a,b,&accepted)) return false;
                        if (!accepted) continue;
                    }
                    if (on_y&&fabsf(d.x)<fabsf(d.y)&&fabsf(d.y)>fabsf(move.y))
                        continue; /* owner event has already occurred */
                    bool solved;
                    if (!solve(a,b,&work,move,on_y,ops,ctx,stats,&solved)) return false;
                    if (solved) {
                        /* Deliberately add the *current accumulator*, not
                         * the actual geometric depth or carry displacement. */
                        if (on_y) {
                            move.y+=p->terrain_collision.y;
                            search.y+=p->terrain_collision.y;
                        } else {
                            move.x+=p->terrain_collision.x;
                            search.x+=p->terrain_collision.x;
                        }
                    }
                }
            }
        }
        work.z+=move.z;
        if (!finite_xyz(work)) return false;
        p->p=work; /* native canonical displacement position */
        if (a->owner&&a->main_owner_body&&
            (!ops->publish_owner_position||!ops->publish_owner_position(ctx,a,work)))
            return false;
    }
    return true;
}
