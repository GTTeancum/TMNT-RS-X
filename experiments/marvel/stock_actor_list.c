#include "stock_actor_list.h"
#include <string.h>

static bool storage(const MarvelStockActorList *l)
{
    return l && l->rows && l->count<=l->capacity;
}

static void remove_index(MarvelStockActorList *l,size_t i)
{
    --l->count;
    memmove(l->rows+i,l->rows+i+1,(l->count-i)*sizeof *l->rows);
    l->rows[l->count]=NULL;
}

bool marvel_stock_actor_list_insert(MarvelStockActorList *l,const MarvelStockActorListOps *o,
                                   size_t i,MarvelStockActorRow *row,bool loading_base_scenes)
{
    if(!storage(l)||!o||!o->set_scene||!o->set_base_scene_object||!row||
       i>l->count||l->count==l->capacity) return false;
    if(i<l->count) memmove(l->rows+i+1,l->rows+i,(l->count-i)*sizeof *l->rows);
    l->rows[i]=row;
    ++l->count;
    return o->set_scene(o->ctx,row->actor)&&
           o->set_base_scene_object(o->ctx,row->actor,loading_base_scenes);
}

bool marvel_stock_actor_list_add(MarvelStockActorList *l,const MarvelStockActorListOps *o,
                                MarvelStockActorRow *row,bool loading_base_scenes)
{
    return l&&marvel_stock_actor_list_insert(l,o,l->count,row,loading_base_scenes);
}

size_t marvel_stock_actor_list_count(void *ctx)
{
    const MarvelStockActorList *l=ctx;
    return l?l->count:0;
}

bool marvel_stock_actor_list_at(void *ctx,size_t i,MarvelStage01Id *out)
{
    const MarvelStockActorList *l=ctx;
    if(!storage(l)||i>=l->count||!l->rows[i]||!out) return false;
    *out=l->rows[i]->actor;
    return true;
}

bool marvel_stock_actor_list_process_removal(MarvelStockActorList *l,
                                             const MarvelStockActorListOps *o,bool remove_nonsaveable)
{
    if(!storage(l)||!o||!o->removal_state||!o->set_disposed||!o->uninit) return false;
    for(size_t remaining=l->count;remaining;){
        size_t i=--remaining;
        MarvelStockActorRow *row=l->rows[i];
        MarvelStockActorRemoval s;
        if(!row||!o->removal_state(o->ctx,row->actor,&s)) return false;
        bool should_remove=s.mark_for_remove||
                            (row->pooled&&!s.active&&!s.keep_from_pool);
        if(!should_remove&&(!remove_nonsaveable||row->saveable)) continue;
        if(!(row->pooled?o->set_disposed(o->ctx,row->actor,true):
                         o->uninit(o->ctx,row->actor))) return false;
        if(i>=l->count||l->rows[i]!=row) return false;
        remove_index(l,i);
    }
    return true;
}

bool marvel_stock_actor_list_remove_by_id(MarvelStockActorList *l,
                                         const MarvelStockActorListOps *o,MarvelCookedGuid id,bool immediate)
{
    if(!storage(l)||!o||!o->read_current_id||!o->remove_current_object_name||
       !o->list_resized_notification||(immediate&&(!o->set_active||!o->uninit))) return false;
    size_t i=0;
    /* GetGameObjectDataByID scans the actual retained list first-to-last;
     * it does not query the Scene2d GUID object map. */
    for(;i<l->count;++i){
        MarvelCookedGuid live;
        if(!l->rows[i]||!o->read_current_id(o->ctx,l->rows[i]->actor,&live)) return false;
        if(!memcmp(live.identity,id.identity,sizeof id.identity)) break;
    }
    if(i==l->count) return true;
    MarvelStockActorRow *row=l->rows[i];
    MarvelStage01Id actor=row->actor;
    if(immediate&&(!o->set_active(o->ctx,actor,false)||!o->uninit(o->ctx,actor))) return false;
    if(!o->remove_current_object_name(o->ctx,actor)) return false;
    if(i>=l->count||l->rows[i]!=row) return false;
    remove_index(l,i);
    return o->list_resized_notification(o->ctx);
}

static size_t layer_count(void *p)
{return marvel_stock_actor_list_count(((MarvelStockActorListLayer *)p)->list);}
static bool layer_at(void *p,size_t i,MarvelStage01Id *id)
{return marvel_stock_actor_list_at(((MarvelStockActorListLayer *)p)->list,i,id);}
static bool layer_remove(void *p)
{
    MarvelStockActorListLayer *l=p;
    return marvel_stock_actor_list_process_removal(l->list,&l->mutations,false);
}
static bool layer_state(void *p,MarvelStage01Id id,MarvelStockLayerActorState *s)
{
    const MarvelStockLayerOps *n=&((MarvelStockActorListLayer *)p)->native;
    return n->state(n->ctx,id,s);
}
static bool layer_actor(void *p,MarvelStage01Id id,MarvelStockLayerActorStep step,float dt)
{
    const MarvelStockLayerOps *n=&((MarvelStockActorListLayer *)p)->native;
    return n->actor(n->ctx,id,step,dt);
}
#define PASS_BOOL(name) static bool name(void *p) {\
    const MarvelStockLayerOps *n=&((MarvelStockActorListLayer *)p)->native; return n->name(n->ctx);}
#define PASS_DT(name) static bool name(void *p,float dt) {\
    const MarvelStockLayerOps *n=&((MarvelStockActorListLayer *)p)->native; return n->name(n->ctx,dt);}
PASS_BOOL(has_go_list)
PASS_BOOL(scene_present)
PASS_BOOL(scene_is_active)
PASS_BOOL(scene_is_ready)
PASS_BOOL(post_visibility_bounds_tail)
PASS_DT(layer_tick)
PASS_DT(layer_post_tick)
PASS_DT(layer_freeze_frame)
#undef PASS_DT
#undef PASS_BOOL

bool marvel_stock_actor_list_layer_bind(MarvelStockActorListLayer *l,MarvelStockLayerOps *out)
{
    if(!l||!out||out==&l->native||!storage(l->list)||!l->mutations.removal_state||
       !l->mutations.set_disposed||!l->mutations.uninit) return false;
    const MarvelStockLayerOps *n=&l->native;
    if(!n->state||!n->actor||!n->layer_tick||!n->layer_post_tick||!n->layer_freeze_frame||
       !n->has_go_list||!n->scene_present||!n->scene_is_active||!n->scene_is_ready||
       !n->post_visibility_bounds_tail) return false;
    *out=(MarvelStockLayerOps){.ctx=l,.layer_tick=layer_tick,.layer_post_tick=layer_post_tick,
        .layer_freeze_frame=layer_freeze_frame,.has_go_list=has_go_list,.scene_present=scene_present,
        .scene_is_active=scene_is_active,.scene_is_ready=scene_is_ready,
        .count=layer_count,.at=layer_at,.state=layer_state,.actor=layer_actor,
        .remove_marked=layer_remove,.post_visibility_bounds_tail=post_visibility_bounds_tail};
    return true;
}
