#ifndef MARVEL_STOCK_STAGE01_SCENE_RUNTIME_H
#define MARVEL_STOCK_STAGE01_SCENE_RUNTIME_H
#include "solo_world_order.h"
#include "cooked_stage01_content.h"
#include "stock_game_object_layer.h"
#include "stock_displacement.h"
#include "stock_stage01_terrain_sweep.h"
#include "stock_scene_camera_collision.h"
#include "stock_body_links.h"
#include "stock_attack_pass.h"
#include "opening_hud_receipts.h"

typedef struct MarvelStockStage01SceneServices {
    void *world;
    MarvelSceneReadClocks observe_scene_clocks;
    MarvelSceneWriteFreeze set_scene_freeze;
    /* Backend steps below are real stock operations, not diagnostic
     * fixture poses. This hook is not called for steps owned by the core. */
    MarvelWorldDispatch remaining_phase;
    bool (*native_tile_layers_before_go)(void *,MarvelWorldPhase,float);
    bool (*native_playfield_after_go)(void *,MarvelWorldPhase,float);
    size_t (*active_body_count)(void *); /* live source CollisionManager cache */
    bool (*active_body)(void *,size_t,MarvelSoloBody **,MarvelStockDisplacement **);
    bool (*active_body_terrain)(void *,size_t,MarvelStockTerrainSweepOps *);
    bool (*read_physical_camera)(void *,MarvelStockPhysicalCamera *);
    bool (*read_body_camera_follow)(void *,size_t,MarvelStockBodyFollow *);
    bool (*after_camera_body_position)(void *,size_t,const MarvelSoloBody *);
    bool (*read_link_parent)(void *,size_t,bool *has_parent);
} MarvelStockStage01SceneServices;

typedef struct MarvelStockStage01SceneRuntime {
    const MarvelStage01NativeContent *content;
    const MarvelStage01Boot *boot_result;
    MarvelStockStage01SceneServices native;
    MarvelStockLayerOps layer;
    MarvelStockBodyLinkOps rigid_links;
    MarvelStockLayerTickOrder next_tick;
    MarvelStockAttackDrainOps attack_drain;
    const MarvelStockAttackOps *attack_ops;
    void *attack_world;
    MarvelStockPendingAttacks pending_attacks;
    MarvelAttackCaches attack_caches;
    MhdDamageDisplay *damage_display;
    bool failed;
} MarvelStockStage01SceneRuntime;

/* One original Scene2d visit once Stage.Init/Reset and actual typed actor
 * construction have succeeded. No separate mock path or ready timer. */
bool marvel_stock_stage01_scene_tick(MarvelStockStage01SceneRuntime *,float raw_dt);
#endif
