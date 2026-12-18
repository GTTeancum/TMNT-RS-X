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

bool marvel_stock_actor_list_add(MarvelStockActorList *l,const MarvelStockActorListOps *o,
                                MarvelStockActorRow *row,bool loading_base_scenes)
{
    if(!storage(l)||!o||!o->set_scene||!o->set_base_scene_object||!row||l->count==l->capacity)
        return false;
    l->rows[l->count++]=row;
    return o->set_scene(o->ctx,row->actor)&&
           o->set_base_scene_object(o->ctx,row->actor,loading_base_scenes);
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
