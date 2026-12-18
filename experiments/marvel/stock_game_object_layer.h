#ifndef MARVEL_STOCK_GAME_OBJECT_LAYER_H
#define MARVEL_STOCK_GAME_OBJECT_LAYER_H
#include "stage01_boot.h"

typedef enum MarvelStockLayerActorStep {
    MARVEL_LAYER_ACTOR_INIT,MARVEL_LAYER_ACTOR_LOAD,MARVEL_LAYER_ACTOR_PRE_TICK,
    MARVEL_LAYER_ACTOR_TICK,MARVEL_LAYER_ACTOR_POST_TICK,MARVEL_LAYER_ACTOR_DISABLE_BODY,
    MARVEL_LAYER_ACTOR_VISIBILITY,MARVEL_LAYER_ACTOR_FREEZE_FRAME
} MarvelStockLayerActorStep;
typedef struct MarvelStockLayerActorState {
    bool active,initialized,should_tick,tick_when_not_ready,scene_admits;
    bool has_body,needs_visibility_check;
} MarvelStockLayerActorState;
typedef struct MarvelStockLayerOps {
    void *ctx;
    bool (*layer_tick)(void *,float);
    bool (*layer_post_tick)(void *,float);
    bool (*layer_freeze_frame)(void *,float);
    bool (*has_go_list)(void *);
    bool (*scene_present)(void *);
    bool (*scene_is_active)(void *);
    bool (*scene_is_ready)(void *);
    size_t (*count)(void *);
    bool (*at)(void *,size_t,MarvelStage01Id *);
    bool (*state)(void *,MarvelStage01Id,MarvelStockLayerActorState *);
    bool (*actor)(void *,MarvelStage01Id,MarvelStockLayerActorStep,float);
    bool (*remove_marked)(void *); /* native ProcessRemoval(false) */
    bool (*post_visibility_bounds_tail)(void *); /* source noneditor dirty/bounds pass */
} MarvelStockLayerOps;

typedef struct MarvelStockLayerTickOrder {
    MarvelStage01Id *actual_order;
    size_t capacity,count;
} MarvelStockLayerTickOrder;

bool marvel_stock_game_object_layer_tick(const MarvelStockLayerOps *,MarvelStockLayerTickOrder *,float dt);
bool marvel_stock_game_object_layer_post(const MarvelStockLayerOps *,float dt);
bool marvel_stock_game_object_layer_freeze(const MarvelStockLayerOps *,MarvelStockLayerTickOrder *,float dt);
#endif
