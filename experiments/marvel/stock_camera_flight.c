#include "stock_camera_flight.h"
#include <string.h>

static bool valid(const MarvelStockFlight *s)
{
    return s&&s->count<=s->capacity&&(s->hashes||!s->capacity);
}

bool marvel_stock_flight_may_enter(const MarvelStockFlight *s)
{
    return valid(s)&&s->allowed_timer<=0.f&&
           (s->max_in_flight<=0||s->count<(size_t)s->max_in_flight);
}

void marvel_stock_flight_timer_tick(MarvelStockFlight *s,float dt)
{
    /* Called after GameObject2d.Tick but before the camera block's FSM.
     * No clamp: source permits the last subtraction to go negative. */
    if(s&&s->allowed_timer>0.f) s->allowed_timer-=dt;
}

bool marvel_stock_camera_block_tick(MarvelStockFlight *s,void *ctx,MarvelStage01Id trigger,
                                    float dt,MarvelStockFlightTick base,MarvelStockFlightTick fsm)
{
    if(!valid(s)||!trigger||!base||!fsm||!base(ctx,trigger,dt)) return false;
    marvel_stock_flight_timer_tick(s,dt);
    return fsm(ctx,trigger,dt);
}

static bool key(const MarvelStockFlightOps *o,MarvelStage01Id actor,int32_t *hash)
{
    *hash=0;
    if(!actor) return true;
    MarvelCookedGuid id;
    if(!o||!o->get_id||!o->stock_guid_hash||
       !o->get_id(o->ctx,actor,&id)||!o->get_id(o->ctx,actor,&id)) return false;
    if(!o->stock_guid_hash(o->ctx,id)) return true;
    if(!o->get_id(o->ctx,actor,&id)) return false;
    *hash=o->stock_guid_hash(o->ctx,id);
    return true;
}

static size_t find(const MarvelStockFlight *s,int32_t hash)
{
    size_t i=0;
    while(i<s->count&&s->hashes[i]!=hash) ++i;
    return i;
}

bool marvel_stock_flight_start(MarvelStockFlight *s,const MarvelStockFlightOps *o,MarvelStage01Id actor)
{
    int32_t h;
    if(!valid(s)||!key(o,actor,&h)) return false;
    if(!h||find(s,h)<s->count) return true;
    if(s->count==s->capacity) return false;
    s->hashes[s->count++]=h;
    if(s->max_delay>s->min_delay){
        double n;
        const float span=s->max_delay-s->min_delay;
        if(!o->new_random_first_double||!o->new_random_first_double(o->ctx,&n)||
           !(n>=0.&&n<1.)) return false;
        s->allowed_timer=(float)(n*(double)span); /* intentionally no +min_delay */
    } else s->allowed_timer=s->max_delay;
    return true;
}

bool marvel_stock_flight_finish(MarvelStockFlight *s,const MarvelStockFlightOps *o,MarvelStage01Id actor)
{
    int32_t h;
    if(!valid(s)||!key(o,actor,&h)) return false;
    if(!h) return true;
    const size_t i=find(s,h);
    if(i==s->count) return true;
    --s->count;
    memmove(s->hashes+i,s->hashes+i+1,(s->count-i)*sizeof *s->hashes);
    return true;
}

bool marvel_stock_find_flight_block(const MarvelStockFlightBlocks *b,const MarvelStockFlightOps *o,
                                   MarvelStage01Id actor,MarvelStage01Id *out)
{
    if(!actor||!out||!b||!b->has_actual_scene||!b->block_count||!b->at_block||
       !b->wave_count||!b->wave_group||!b->member_count||!b->member_key||!o||!o->get_id) return false;
    bool scene;
    if(!b->has_actual_scene(b->ctx,actor,&scene)) return false;
    *out=0;
    if(!scene) return true;
    for(size_t k=0;k<b->block_count(b->ctx,actor);++k){
        MarvelStage01Id trigger;
        if(!b->at_block(b->ctx,actor,k,&trigger)||!trigger) return false;
        for(size_t w=0;w<b->wave_count(b->ctx,trigger);++w){
            MarvelStage01Id group;
            if(!b->wave_group(b->ctx,trigger,w,&group)||!group) return false;
            for(size_t m=0;m<b->member_count(b->ctx,group);++m){
                MarvelCookedGuid member,id;
                if(!b->member_key(b->ctx,group,m,&member)||!o->get_id(o->ctx,actor,&id)) return false;
                if(!memcmp(member.identity,id.identity,sizeof id.identity)){
                    *out=trigger;
                    return true;
                }
            }
        }
    }
    return true;
}

bool marvel_stock_enemy_release_flight(const MarvelStockFlightBlocks *b,const MarvelStockFlightOps *o,
                                       void *ctx,MarvelStockFlightResolve resolve,MarvelStage01Id actor)
{
    MarvelStage01Id trigger;
    MarvelStockFlight *state=NULL;
    if(!resolve||!marvel_stock_find_flight_block(b,o,actor,&trigger)) return false;
    return !trigger||(resolve(ctx,trigger,&state)&&marvel_stock_flight_finish(state,o,actor));
}
