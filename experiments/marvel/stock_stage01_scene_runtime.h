#ifndef MARVEL_STOCK_STAGE01_SCENE_RUNTIME_H
#define MARVEL_STOCK_STAGE01_SCENE_RUNTIME_H
#include "solo_world_order.h"
#include "cooked_stage01_content.h"
#include "stock_game_object_layer.h"
#include "stock_actor_list.h"
#include "stock_displacement.h"
#include "stock_stage01_terrain_sweep.h"
#include "stock_scene_camera_collision.h"
#include "stock_body_links.h"
#include "stock_body_pairs.h"
#include "stock_scene_contact_bind.h"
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
    /* Must expose the same retained ordered body cache drained by the
     * scene at CAPTURE_CACHE. An independent actor-list view is rejected. */
    size_t (*active_body_count)(void *);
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
    MarvelBodyPairOps rigid_pairs;
    MarvelStockPendingBodies pending_bodies;
    MarvelBodyPairCache body_cache;
    MarvelBodyPairStats body_pair_stats;
    MarvelStockLayerTickOrder next_tick;
    MarvelStockContactBind contacts; /* same live actor registry as physical passes */
    MarvelStockPendingAttacks pending_attacks;
    MarvelAttackCaches attack_caches;
    MhdDamageDisplay *damage_display;
    bool failed;
} MarvelStockStage01SceneRuntime;

/* Native object/displacement setters call this on actual invalidation, at
 * the original site, not by rescan or at a fabricated render boundary. */
bool marvel_stock_stage01_scene_invalidate_body(MarvelStockStage01SceneRuntime *,MarvelBodyPairItem *,
                                                bool disable_invalidate,bool owner_found_in_scene);
size_t marvel_stock_stage01_scene_active_body_count(const MarvelStockStage01SceneRuntime *);
bool marvel_stock_stage01_scene_active_body(const MarvelStockStage01SceneRuntime *,size_t,
                                            MarvelSoloBody **,MarvelStockDisplacement **);

/* Bind the single retained list before the first scene visit. The list and
 * native services remain alive for the scene lifetime. */
bool marvel_stock_stage01_scene_bind_actor_list(MarvelStockStage01SceneRuntime *,
                                                MarvelStockActorListLayer *);

/* One original Scene2d visit once Stage.Init/Reset and actual typed actor
 * construction have succeeded. No separate mock path or ready timer. */
bool marvel_stock_stage01_scene_tick(MarvelStockStage01SceneRuntime *,float raw_dt);
#endif
