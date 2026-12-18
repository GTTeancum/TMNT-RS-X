#include "stock_attack_pass.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>

static size_t find(const MarvelAttackSet *s,MarvelAttackActor id)
{
    for (size_t i=0;i<s->count;++i)
        if (s->id[i]==id) return i;
    return s->count;
}

static bool add(MarvelAttackSet *s,MarvelAttackActor id)
{
    if (find(s,id)!=s->count) return true;
    if (s->count==MARVEL_ATTACK_CACHE_LIMIT) return false;
    s->id[s->count++]=id;
    return true;
}

static void remove_actor(MarvelAttackSet *s,MarvelAttackActor id)
{
    const size_t p=find(s,id);
    if (p==s->count) return;
    --s->count;
    for (size_t i=p;i<s->count;++i)
        s->id[i]=s->id[i+1];
}

bool marvel_stock_rect_is_empty(MarvelStockRect r)
{
    return !r.width && !r.height && !r.x && !r.y;
}

static bool discrete_int(float x)
{
    return isfinite(x) && (double)x>=INT32_MIN && (double)x<=INT32_MAX;
}

static int32_t quadrant(int32_t x)
{
    /* Defined arithmetic >> 8 even on C implementations where signed
     * negative right shift is not guaranteed. */
    return x>=0?x/256:-1-(int32_t)((-(int64_t)x-1)/256);
}

bool marvel_stock_attack_quadrant_candidate(MarvelStockRect r,
    float ax,float ay,float x,float y,float vx,float vy)
{
    const float ox=(float)r.x,oy=(float)r.y;
    if (!discrete_int(ox) || !discrete_int(oy) || !discrete_int(x) ||
        !discrete_int(y) || !discrete_int(ax) || !discrete_int(ay) ||
        !isfinite(vx) || !isfinite(vy))
        return false;
    const int64_t attack_quad_x=quadrant((int32_t)ox),attack_quad_y=quadrant((int32_t)oy);
    const int64_t target_quad_x=quadrant((int32_t)x),target_quad_y=quadrant((int32_t)y);
    const int64_t w=(int64_t)quadrant(r.width)+(int32_t)ax;
    const int64_t h=(int64_t)quadrant(r.height)+(int32_t)ay;
    if (w<INT32_MIN || w>INT32_MAX || h<INT32_MIN || h>INT32_MAX)
        return false;
    return (float)llabs(attack_quad_x-target_quad_x)<=(float)w+(vx-1.0f) &&
           (float)llabs(attack_quad_y-target_quad_y)<=(float)h+(vy-1.0f);
}

static bool cache_bounds(const MarvelAttackCaches *s)
{
    return s && s->attacker.count<=MARVEL_ATTACK_CACHE_LIMIT &&
           s->defender.count<=MARVEL_ATTACK_CACHE_LIMIT &&
           s->enemy.count<=MARVEL_ATTACK_CACHE_LIMIT && s->friendly.count<=MARVEL_ATTACK_CACHE_LIMIT;
}

bool marvel_stock_attack_cache_update(MarvelAttackCaches *s,const MarvelAttackInvalidation *v,size_t n)
{
    if (!cache_bounds(s) || (!v&&n)) return false;
    /* Non-authoritative is a distinct source route. Do not partially apply
     * a mixed batch under local assumptions. Null entries are skipped. */
    for (size_t i=0;i<n;++i)
        if (v[i].actual_object && !v[i].authority) return false;
    for (size_t i=0;i<n;++i) {
        const MarvelAttackInvalidation a=v[i];
        const MarvelAttackActor id=a.actual_object;
        if (!id) continue;
        if (!a.active || !a.vulnerability_flags ||
            !(a.type_can_use_default_boxes||a.vulnerability_has_nonempty)) {
            remove_actor(&s->defender,id);
            remove_actor(&s->enemy,id);
            remove_actor(&s->friendly,id);
        } else {
            if (!add(&s->defender,id)) return false;
            /* Stock adds eligible category caches here, but does not drop
             * a previously retained category just because this mask changed. */
            if ((a.vulnerability_flags&132u) && !add(&s->enemy,id)) return false;
            if ((a.vulnerability_flags&2u) && !add(&s->friendly,id)) return false;
        }
        if (!a.active || (a.body_present&&!a.body_enabled) || !a.attack_flags ||
            !(a.type_can_use_default_boxes||a.attack_has_nonempty))
            remove_actor(&s->attacker,id);
        else if (!add(&s->attacker,id))
            return false;
    }
    return true;
}

bool marvel_stock_attack_invalidate(MarvelStockPendingAttacks *p,MarvelAttackActor id,
                                    bool disable_invalidate,bool collision_manager_can_treat)
{
    if (!p||p->dirty_objects.count>MARVEL_ATTACK_CACHE_LIMIT) return false;
    if (disable_invalidate||!id||!collision_manager_can_treat) return true;
    if (p->draining)
        /* A new item during stock enumeration invalidates its CLR Enumerator;
         * the supported local getter path performs no such mutation. */
        return find(&p->dirty_objects,id)<p->dirty_objects.count;
    return add(&p->dirty_objects,id);
}

bool marvel_stock_attack_drain(MarvelStockPendingAttacks *p,MarvelAttackCaches *c,
                               const MarvelStockAttackDrainOps *o)
{
    if (!p||!cache_bounds(c)||!o||!o->read_and_enqueue_live_body||!o->read_live_attack_flags||
        p->draining||p->dirty_objects.count>MARVEL_ATTACK_CACHE_LIMIT)
        return false;
    p->draining=true;
    for (size_t i=0;i<p->dirty_objects.count;++i) {
        const MarvelAttackActor id=p->dirty_objects.id[i];
        bool body_present=false,body_enabled=false;
        MarvelAttackInvalidation row={0};
        if (!o->read_and_enqueue_live_body(o->ctx,id,&body_present,&body_enabled)||
            !o->read_live_attack_flags(o->ctx,id,&row))
            return false; /* native callback failure, not safe to retry the batch */
        row.actual_object=id;
        row.body_present=body_present;
        row.body_enabled=body_enabled;
        if (!marvel_stock_attack_cache_update(c,&row,1)) return false;
    }
    p->dirty_objects.count=0;
    p->draining=false;
    return true;
}

bool marvel_stock_attack_pass(const MarvelAttackCaches *c,const MarvelStockAttackOps *o,void *ctx)
{
    if (!cache_bounds(c) || !o || !o->should_process || !o->skip_vulnerability ||
        !o->attack_count || !o->attack_read || !o->candidate || !o->vulnerability_count ||
        !o->intersects_one || !o->attacker_contact_hook || !o->defender_contact_hook || !o->apply)
        return false;
    for (size_t i=0;i<c->attacker.count;++i) {
        MarvelAttackActor a=c->attacker.id[i];
        bool process;
        if (!o->should_process(ctx,a,&process)) return false;
        if (!process) continue;
        unsigned attacks;
        if (!o->attack_count(ctx,a,&attacks)) return false;
        for (unsigned j=0;j<attacks;++j) {
            MarvelLiveAttackBox box;
            if (!o->attack_read(ctx,a,j,&box)) return false;
            if (marvel_stock_rect_is_empty(box.box) || !box.damage_present) continue;
            const MarvelAttackSet *v=box.target_flags==132u?&c->enemy:
                                    box.target_flags==2u?&c->friendly:&c->defender;
            for (size_t k=0;k<v->count;++k) {
                const MarvelAttackActor b=v->id[k];
                bool skip,eligible;
                if (!o->should_process(ctx,b,&process)) return false;
                if (!process) continue;
                if (!o->skip_vulnerability(ctx,b,&skip)) return false;
                if (skip) continue;
                if (!o->candidate(ctx,a,&box,b,&eligible)) return false;
                if (!eligible) continue;
                unsigned vulnerabilities;
                if (!o->vulnerability_count(ctx,b,&vulnerabilities) ||
                    vulnerabilities>MARVEL_ATTACK_CONTACT_LIMIT) return false;
                int detected[MARVEL_ATTACK_CONTACT_LIMIT]; size_t n=0;
                for (unsigned m=0;m<vulnerabilities;++m) {
                    bool intersects;
                    if (!o->intersects_one(ctx,a,j,&box,b,m,&intersects)) return false;
                    if (intersects) detected[n++]=(int)m;
                }
                if (!n) continue;
                bool dodged=false;
                if (!o->attacker_contact_hook(ctx,a,b,detected,&n,MARVEL_ATTACK_CONTACT_LIMIT) ||
                    n>MARVEL_ATTACK_CONTACT_LIMIT ||
                    !o->defender_contact_hook(ctx,b,box.damage_handle,detected,&n,MARVEL_ATTACK_CONTACT_LIMIT,&dodged) ||
                    n>MARVEL_ATTACK_CONTACT_LIMIT)
                    return false;
                for (size_t m=0;m<n;++m) {
                    if (!dodged && detected[m]==-1) continue;
                    if (!o->apply(ctx,a,j,&box,b,detected[m],dodged)) return false;
                }
            }
        }
    }
    return true;
}
