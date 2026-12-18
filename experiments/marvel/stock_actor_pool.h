#ifndef MARVEL_STOCK_ACTOR_POOL_H
#define MARVEL_STOCK_ACTOR_POOL_H

#include "stock_actor_list.h"
#include "stock_displacement.h"

typedef enum MarvelStockPoolStep {
    MARVEL_POOL_DISPOSED_FALSE,MARVEL_POOL_START_ACTIVE_TRUE,MARVEL_POOL_CREATOR_NULL,
    MARVEL_POOL_INIT,MARVEL_POOL_RESET,MARVEL_POOL_POST_RESET,MARVEL_POOL_LOAD,
    MARVEL_POOL_JUST_SPAWNED,MARVEL_POOL_ACTIVE_FALSE,MARVEL_POOL_DISPOSED_TRUE,
    MARVEL_POOL_DETACH_SCENE
} MarvelStockPoolStep;
typedef enum MarvelStockPoolGrowth {
    MARVEL_POOL_EXISTING_EXHAUSTED,MARVEL_POOL_MISSING
} MarvelStockPoolGrowth;

typedef struct MarvelStockPoolRequest {
    const char *path;
    MarvelRingPoint initial_position;
    MarvelCookedGuid requested_id;
    int32_t player_lane; /* -1 means unrestricted */
    bool constructor_flag;
} MarvelStockPoolRequest;

typedef struct MarvelStockActorPoolOps {
    void *ctx;
    bool (*enter_reentrant_lock)(void *);
    void (*leave_reentrant_lock)(void *);
    bool (*find_path)(void *,const char *,bool *,size_t *);
    bool (*row)(void *,const char *,size_t,MarvelStockActorRow **);
    bool (*get_guid)(void *,MarvelStage01Id,MarvelCookedGuid *);
    bool (*set_guid)(void *,MarvelStage01Id,MarvelCookedGuid);
    bool (*disposed)(void *,MarvelStage01Id,bool *);
    bool (*disposed_time_ticks)(void *,MarvelStage01Id,int64_t *);
    bool (*read_max_players)(void *,int32_t *);
    bool (*read_active_scene)(void *,bool *);
    bool (*attach_active_scene)(void *,MarvelStage01Id);
    bool (*append_scene_row)(void *,MarvelStockActorRow *);
    bool (*registered_maximum)(void *,const char *,bool *,int32_t *);
    bool (*grow)(void *,const char *,int32_t,bool,MarvelStockPoolGrowth);
    bool (*initial_position)(void *,MarvelStage01Id,MarvelRingPoint);
    bool (*initialized)(void *,MarvelStage01Id,bool *);
    bool (*actor)(void *,MarvelStage01Id,MarvelStockPoolStep);
} MarvelStockActorPoolOps;

/* Original local retail path only; network packet sending and editor paths
 * are separately owned. A successful call may yield no actor if the real
 * active scene is absent; failure does not substitute an unmanaged actor. */
bool marvel_stock_pool_spawn_local(const MarvelStockActorPoolOps *,
                                   const MarvelStockPoolRequest *,MarvelStockActorRow **);
bool marvel_stock_pool_unspawn_base(const MarvelStockActorPoolOps *,MarvelStage01Id);
#endif
