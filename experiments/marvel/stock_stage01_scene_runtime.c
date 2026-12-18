#include "stock_stage01_scene_runtime.h"

static bool read_clocks(void *ctx,MarvelSceneClocks *out)
{
    MarvelStockStage01SceneRuntime *s=ctx;
    return s->native.observe_scene_clocks(s->native.world,out);
}
static bool write_freeze(void *ctx,float v)
{
    MarvelStockStage01SceneRuntime *s=ctx;
    return s->native.set_scene_freeze(s->native.world,v);
}

static bool layer(MarvelStockStage01SceneRuntime *s,MarvelWorldPhase p,float dt)
{
    if (!s->native.native_tile_layers_before_go(s->native.world,p,dt)) return false;
    bool ok;
    if (p==MARVEL_SCENE_PLAYFIELD_TICK)
        ok=marvel_stock_game_object_layer_tick(&s->layer,&s->next_tick,dt);
    else if (p==MARVEL_SCENE_PLAYFIELD_POST_TICK)
        ok=marvel_stock_game_object_layer_post(&s->layer,dt);
    else
        ok=marvel_stock_game_object_layer_freeze(&s->layer,&s->next_tick,dt);
    return ok&&s->native.native_playfield_after_go(s->native.world,p,dt);
}
static bool step(void *ctx,MarvelWorldPhase p,float dt)
{
    MarvelStockStage01SceneRuntime *s=ctx;
    switch (p) {
        case MARVEL_SCENE_PLAYFIELD_TICK:
        case MARVEL_SCENE_PLAYFIELD_POST_TICK:
        case MARVEL_SCENE_FREEZE_ONLY_LAYERS:
            return layer(s,p,dt);
        case MARVEL_BODY_TICK_ALL:
            for (size_t i=0;i<s->native.active_body_count(s->native.world);++i) {
                MarvelSoloBody *body=NULL;
                MarvelStockDisplacement *stock=NULL;
                if (!s->native.active_body(s->native.world,i,&body,&stock)||
                    !marvel_stock_rigid_body_tick(body,stock,dt))
                    return false;
            }
            return true;
        case MARVEL_ATTACK_VISIT_LIVE_BOXES:
            return marvel_stock_attack_drain(&s->pending_attacks,&s->attack_caches,&s->attack_drain)&&
                   marvel_stock_attack_pass(&s->attack_caches,s->attack_ops,s->attack_world);
        case MARVEL_SCENE_DAMAGE_DISPLAY:
            return mhd_tick_display(s->damage_display,dt);
        default:
            return s->native.remaining_phase(s->native.world,p,dt);
    }
}

bool marvel_stock_stage01_scene_tick(MarvelStockStage01SceneRuntime *s,float dt)
{
    if (!s||s->failed||!s->content||!s->content->has_collision||!s->content->has_ground||
        !s->content->has_object_layer||!s->content->height_rows||
        !s->boot_result||s->boot_result->failed||!s->boot_result->focused||
        !s->native.observe_scene_clocks||!s->native.set_scene_freeze||!s->native.remaining_phase||
        !s->native.native_tile_layers_before_go||!s->native.native_playfield_after_go||
        !s->native.active_body_count||!s->native.active_body||!s->attack_ops||!s->damage_display)
        return false;

    const MarvelSoloSceneOps clocks={.phase=step,.read=read_clocks,.write_freeze=write_freeze,.local_seats=1};
    if (!marvel_solo_scene_tick(&clocks,s,dt)) {
        s->failed=true; /* a partial stock tick is not rolled back and replayed */
        return false;
    }
    return true;
}
