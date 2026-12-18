#ifndef MARVEL_STOCK_ACTOR_LIST_H
#define MARVEL_STOCK_ACTOR_LIST_H

#include "cooked_scene_read.h"
#include "stock_game_object_layer.h"

/* Stable authored/runtime row objects are owned by the provider. List indices
 * are neither actor handles nor GUIDs. A provider must retain each row across
 * its native callbacks, including an actor's Uninit and scene detach. */
typedef struct MarvelStockActorRow {
    MarvelStage01Id actor;
    bool pooled,saveable;
} MarvelStockActorRow;

typedef struct MarvelStockActorRemoval {
    bool mark_for_remove,active,keep_from_pool;
} MarvelStockActorRemoval;

typedef struct MarvelStockActorList {
    MarvelStockActorRow **rows;
    size_t count,capacity;
} MarvelStockActorList;

typedef struct MarvelStockActorListOps {
    void *ctx;
    /* Managed-runtime paths serialize append/attach and removal. The native
     * caller owns the same lock/scene thread; no callback may insert/remove
     * this list in the middle of a serialized visit without explicit support. */
    bool (*set_scene)(void *,MarvelStage01Id);
    bool (*set_base_scene_object)(void *,MarvelStage01Id,bool);
    bool (*removal_state)(void *,MarvelStage01Id,MarvelStockActorRemoval *);
    bool (*set_disposed)(void *,MarvelStage01Id,bool);
    bool (*uninit)(void *,MarvelStage01Id);
    bool (*set_active)(void *,MarvelStage01Id,bool);
    bool (*read_current_id)(void *,MarvelStage01Id,MarvelCookedGuid *);
    bool (*remove_current_object_name)(void *,MarvelStage01Id);
    bool (*list_resized_notification)(void *);
} MarvelStockActorListOps;

bool marvel_stock_actor_list_insert(MarvelStockActorList *,const MarvelStockActorListOps *,
                                   size_t,MarvelStockActorRow *,bool);
bool marvel_stock_actor_list_add(MarvelStockActorList *,const MarvelStockActorListOps *,
                                MarvelStockActorRow *,bool loading_base_scenes);
bool marvel_stock_actor_list_at(void *,size_t,MarvelStage01Id *);
size_t marvel_stock_actor_list_count(void *);
bool marvel_stock_actor_list_process_removal(MarvelStockActorList *,
                                             const MarvelStockActorListOps *,bool remove_nonsaveable);
bool marvel_stock_actor_list_remove_by_id(MarvelStockActorList *,
                                         const MarvelStockActorListOps *,MarvelCookedGuid,bool immediate);
/* Uses the same retained list for Tick/PostTick/FreezeFrame. The native
 * source owns actor state, virtual operations and platform scene clocks. */
typedef struct MarvelStockActorListLayer {
    MarvelStockActorList *list;
    MarvelStockActorListOps mutations;
    MarvelStockLayerOps native;
} MarvelStockActorListLayer;
bool marvel_stock_actor_list_layer_bind(MarvelStockActorListLayer *,MarvelStockLayerOps *);
#endif
