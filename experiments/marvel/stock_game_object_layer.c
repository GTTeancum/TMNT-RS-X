#include "stock_game_object_layer.h"
#include <math.h>

static bool ready(const MarvelStockLayerOps *o,float dt)
{
    return o&&o->has_go_list&&o->scene_present&&o->scene_is_active&&o->scene_is_ready&&
           o->count&&o->at&&o->state&&o->actor&&isfinite(dt)&&dt>=0.0f;
}

static bool get(const MarvelStockLayerOps *o,size_t i,MarvelStage01Id *id,MarvelStockLayerActorState *a)
{
    return o->at(o->ctx,i,id)&&*id&&o->state(o->ctx,*id,a);
}
static bool can_tick(const MarvelStockLayerOps *o,const MarvelStockLayerActorState *a)
{
    return a->active&&(o->scene_is_ready(o->ctx)||a->tick_when_not_ready)&&a->should_tick&&a->scene_admits;
}
bool marvel_stock_game_object_layer_tick(const MarvelStockLayerOps *o,MarvelStockLayerTickOrder *s,float dt)
{
    if (!s||(!s->actual_order&&s->capacity)||!ready(o,dt)||!o->layer_tick||!o->layer_tick(o->ctx,dt))
        return false;
    if (!o->has_go_list(o->ctx)) return true;
    for (size_t i=0;i<o->count(o->ctx);++i) {
        MarvelStage01Id id;
        MarvelStockLayerActorState a={0};
        if (!get(o,i,&id,&a)) return false;
        if (!a.initialized&&(!o->actor(o->ctx,id,MARVEL_LAYER_ACTOR_INIT,0.0f)||
                            !o->actor(o->ctx,id,MARVEL_LAYER_ACTOR_LOAD,0.0f)))
            return false;
    }
    if (!o->scene_present(o->ctx)) return true;
    s->count=0;
    for (size_t i=0;i<o->count(o->ctx);++i) {
        MarvelStage01Id id;
        MarvelStockLayerActorState a={0};
        if (!get(o,i,&id,&a)) return false;
        if (!can_tick(o,&a)) continue;
        if (s->count==s->capacity) return false;
        s->actual_order[s->count++]=id;
    }
    /* Real two-pass snapshot: Tick does not recheck Active/ShouldTick,
     * move new objects into this pass, or replace previous identities. */
    for (size_t i=0;i<s->count;++i)
        if (!o->actor(o->ctx,s->actual_order[i],MARVEL_LAYER_ACTOR_PRE_TICK,0.0f)) return false;
    for (size_t i=0;i<s->count;++i)
        if (!o->actor(o->ctx,s->actual_order[i],MARVEL_LAYER_ACTOR_TICK,dt)) return false;
    return true;
}

bool marvel_stock_game_object_layer_post(const MarvelStockLayerOps *o,float dt)
{
    if (!ready(o,dt)||!o->layer_post_tick||!o->remove_marked||!o->post_visibility_bounds_tail||
        !o->layer_post_tick(o->ctx,dt)||!o->remove_marked(o->ctx))
        return false;
    if (!o->scene_present(o->ctx)||!o->has_go_list(o->ctx)) return false;
    /* PostTick does NOT reuse the earlier snapshot. It queries the live
     * population after marked removal, then walks forward for visibility. */
    for (size_t i=0;i<o->count(o->ctx)&&o->scene_is_active(o->ctx);++i) {
        MarvelStage01Id id;
        MarvelStockLayerActorState a={0};
        if (!get(o,i,&id,&a)) return false;
        if (!a.active||!a.initialized) continue;
        if (a.scene_admits) {
            if (!o->actor(o->ctx,id,MARVEL_LAYER_ACTOR_POST_TICK,dt)) return false;
        } else if (a.has_body&&!o->actor(o->ctx,id,MARVEL_LAYER_ACTOR_DISABLE_BODY,0.0f))
            return false;
    }
    for (size_t i=0;i<o->count(o->ctx);++i) {
        MarvelStage01Id id;
        MarvelStockLayerActorState a={0};
        if (!get(o,i,&id,&a)) return false;
        if (a.should_tick&&a.scene_admits&&a.needs_visibility_check&&
            !o->actor(o->ctx,id,MARVEL_LAYER_ACTOR_VISIBILITY,0.0f))
            return false;
    }
    return o->post_visibility_bounds_tail(o->ctx);
}

bool marvel_stock_game_object_layer_freeze(const MarvelStockLayerOps *o,MarvelStockLayerTickOrder *s,float dt)
{
    if (!s||!ready(o,dt)||!o->layer_freeze_frame||!o->layer_freeze_frame(o->ctx,dt))
        return false;
    if (!o->has_go_list(o->ctx)||!o->scene_present(o->ctx)) return true;
    s->count=0;
    /* Stock freeze-frame does not create a fixed participant snapshot;
     * it visits live layer order once and dispatches distinct handlers. */
    for (size_t i=0;i<o->count(o->ctx);++i) {
        MarvelStage01Id id;
        MarvelStockLayerActorState a={0};
        if (!get(o,i,&id,&a)) return false;
        if (can_tick(o,&a)&&!o->actor(o->ctx,id,MARVEL_LAYER_ACTOR_FREEZE_FRAME,dt))
            return false;
    }
    return true;
}
