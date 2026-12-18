#include "stock_actor_pool.h"
#include <math.h>
#include <string.h>

static bool nonempty(MarvelCookedGuid id)
{
    for(size_t i=0;i<sizeof id.identity;++i) if(id.identity[i]) return true;
    return false;
}
static bool same(MarvelCookedGuid a,MarvelCookedGuid b)
{return !memcmp(a.identity,b.identity,sizeof a.identity);}

static bool activate(const MarvelStockActorPoolOps *o,const MarvelStockPoolRequest *r,
                     MarvelStockActorRow *row,MarvelStockActorRow **out)
{
    bool scene,initialized;
    if(!o->read_active_scene(o->ctx,&scene)) return false;
    if(!scene) return true;
    const MarvelStage01Id id=row->actor;
    MarvelCookedGuid live;
    if(!id||!row->pooled||!o->attach_active_scene(o->ctx,id)||!o->get_guid(o->ctx,id,&live)) return false;
    if(!same(live,r->requested_id)&&nonempty(r->requested_id)&&!o->set_guid(o->ctx,id,r->requested_id))
        return false;
    if(!o->append_scene_row(o->ctx,row)|| /* Scene.AddGameObject attaches a second time */
       !o->actor(o->ctx,id,MARVEL_POOL_DISPOSED_FALSE)||
       !o->initial_position(o->ctx,id,r->initial_position)||
       !o->actor(o->ctx,id,MARVEL_POOL_START_ACTIVE_TRUE)||
       !o->actor(o->ctx,id,MARVEL_POOL_CREATOR_NULL)||
       !o->initialized(o->ctx,id,&initialized)||
       (!initialized&&(!o->actor(o->ctx,id,MARVEL_POOL_INIT)||!o->attach_active_scene(o->ctx,id)))||
       !o->actor(o->ctx,id,MARVEL_POOL_RESET)||!o->actor(o->ctx,id,MARVEL_POOL_POST_RESET)||
       !o->actor(o->ctx,id,MARVEL_POOL_LOAD)||!o->actor(o->ctx,id,MARVEL_POOL_JUST_SPAWNED)) return false;
    *out=row;
    return true;
}

static bool slot(const MarvelStockActorPoolOps *o,const char *path,size_t index,MarvelStockActorRow **row)
{
    return o->row(o->ctx,path,index,row)&&*row&&(*row)->actor;
}

static bool spawn(const MarvelStockActorPoolOps *,const MarvelStockPoolRequest *,MarvelStockActorRow **,unsigned);

static bool spawn_locked(const MarvelStockActorPoolOps *o,const MarvelStockPoolRequest *r,
                         MarvelStockActorRow **out,unsigned depth)
{
    bool exists;
    size_t count;
    if(!o->find_path(o->ctx,r->path,&exists,&count)) return false;
    MarvelStockActorRow *chosen=NULL;
    if(exists){
        if(nonempty(r->requested_id)){
            for(size_t i=0;i<count;++i){
                MarvelStockActorRow *row;
                MarvelCookedGuid current;
                if(!slot(o,r->path,i,&row)||!o->get_guid(o->ctx,row->actor,&current)) return false;
                if(same(current,r->requested_id)){chosen=row;break;}
            }
        }
        if(!chosen){
            int64_t earliest=0;
            for(size_t i=0;i<count;++i){
                if(r->player_lane>=0){
                    int32_t max_players;
                    if(!o->read_max_players||!o->read_max_players(o->ctx,&max_players)||max_players<=0)
                        return false;
                    if(i%(size_t)max_players!=(size_t)r->player_lane) continue;
                }
                MarvelStockActorRow *row;
                bool disposed;
                if(!slot(o,r->path,i,&row)||!o->disposed(o->ctx,row->actor,&disposed)) return false;
                if(disposed){
                    int64_t t;
                    if(!o->disposed_time_ticks(o->ctx,row->actor,&t)) return false;
                    if(!chosen||t<earliest){earliest=t;chosen=row;}
                }
            }
        }
        if(chosen) return activate(o,r,chosen,out);
    }

    int32_t add=5;
    const MarvelStockPoolGrowth reason=exists?MARVEL_POOL_EXISTING_EXHAUSTED:MARVEL_POOL_MISSING;
    if(exists){
        bool limited;
        int32_t max;
        if(!o->registered_maximum||!o->registered_maximum(o->ctx,r->path,&limited,&max)) return false;
        add=2;
        if(limited){
            if(max<0) return false;
            const float growth=(float)max*.2f;
            add=(int32_t)ceil((double)growth);
        }
    }
    if(!o->grow||!o->grow(o->ctx,r->path,add,r->constructor_flag,reason)) return false;
    MarvelStockPoolRequest again=*r;
    again.player_lane=-1;
    again.constructor_flag=true;
    if(!exists) again.requested_id=(MarvelCookedGuid){0}; /* stock short overload */
    return spawn(o,&again,out,depth+1);
}

static bool spawn(const MarvelStockActorPoolOps *o,const MarvelStockPoolRequest *r,
                  MarvelStockActorRow **out,unsigned depth)
{
    if(depth==64||!o->enter_reentrant_lock(o->ctx)) return false;
    const bool success=spawn_locked(o,r,out,depth);
    o->leave_reentrant_lock(o->ctx);
    return success;
}

bool marvel_stock_pool_spawn_local(const MarvelStockActorPoolOps *o,const MarvelStockPoolRequest *r,
                                   MarvelStockActorRow **out)
{
    if(!o||!r||!r->path||!out||!o->enter_reentrant_lock||!o->leave_reentrant_lock||
       !o->find_path||!o->row||!o->get_guid||!o->set_guid||!o->disposed||!o->disposed_time_ticks||
       !o->read_active_scene||!o->attach_active_scene||!o->append_scene_row||!o->initial_position||
       !o->initialized||!o->actor) return false;
    *out=NULL;
    return spawn(o,r,out,0);
}

bool marvel_stock_pool_unspawn_base(const MarvelStockActorPoolOps *o,MarvelStage01Id id)
{
    return o&&o->actor&&id&&o->actor(o->ctx,id,MARVEL_POOL_ACTIVE_FALSE)&&
           o->actor(o->ctx,id,MARVEL_POOL_DISPOSED_TRUE)&&o->actor(o->ctx,id,MARVEL_POOL_DETACH_SCENE);
}
