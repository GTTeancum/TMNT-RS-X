#ifndef MARVEL_STOCK_NATIVE_PLAYFIELD_BOOT_H
#define MARVEL_STOCK_NATIVE_PLAYFIELD_BOOT_H
#include "stock_actor_list.h"

typedef enum MarvelLayerBootPhase {
    MARVEL_NATIVE_LAYER_INIT,MARVEL_NATIVE_LAYER_LOAD,MARVEL_NATIVE_LAYER_RESET
} MarvelLayerBootPhase;
typedef enum MarvelLayerBootActor {
    MARVEL_BOOT_ACTOR_INIT,MARVEL_BOOT_ACTOR_LOAD,MARVEL_BOOT_ACTOR_UNSPAWN,
    MARVEL_BOOT_ACTOR_RESET,MARVEL_BOOT_ACTOR_POST_RESET,MARVEL_BOOT_ACTOR_VISIBILITY
} MarvelLayerBootActor;
typedef struct MarvelLayerBootBounds {
    int32_t x,y,w,h;
} MarvelLayerBootBounds;
typedef struct MarvelNativeLayerBoot {
    void *ctx;
    bool (*layer_base)(void *,MarvelLayerBootPhase);
    bool (*actor)(void *,MarvelStage01Id,MarvelLayerBootActor);
    bool (*initialized)(void *,MarvelStage01Id,bool *);
    bool (*needs_visibility)(void *,MarvelStage01Id,bool *);
    bool (*clear_names)(void *);
    bool (*collision_layer_rect)(void *,MarvelLayerBootBounds *);
    bool (*set_collision_layer_bounds)(void *,MarvelLayerBootBounds);
    bool (*clear_override_bounds)(void *);
    bool (*set_bounds_dirty)(void *,bool);
} MarvelNativeLayerBoot;

bool marvel_stock_native_go_layer_init(const MarvelStockActorList *,const MarvelNativeLayerBoot *);
bool marvel_stock_native_go_layer_load(const MarvelStockActorList *,const MarvelNativeLayerBoot *);
bool marvel_stock_native_go_layer_reset(MarvelStockActorList *,const MarvelStockActorListOps *,
                                       const MarvelNativeLayerBoot *);

typedef enum MarvelNativePlayfieldEvent {
    MARVEL_BOOT_ALLOCATE_SHADOW_TARGET,MARVEL_BOOT_BIND_RENDER_LIST_SHADOW,
    MARVEL_BOOT_POPULATE_TILESETS,MARVEL_BOOT_CLEAR_TILE_FREEZE,
    MARVEL_BOOT_UPDATE_TILESETS,MARVEL_BOOT_GENERATE_HEIGHTMAP,
    MARVEL_BOOT_ENABLE_SHADOWS,MARVEL_BOOT_CLEAR_HIDE_OVERLAY_LAYER
} MarvelNativePlayfieldEvent;

typedef struct MarvelNativePlayfieldBoot {
    void *ctx;
    bool (*read_live_setup)(void *,bool *has_shadow,bool *is_3d);
    bool (*playfield)(void *,MarvelNativePlayfieldEvent,float);
    bool (*owned_overlays)(void *,MarvelStockActorRow **background,MarvelStockActorRow **foreground);
    size_t (*layer_count)(void *);
    bool (*layer_at)(void *,size_t,MarvelStage01Id *,bool *is_objects,bool *is_collision_tile);
    bool (*layer_init)(void *,MarvelStage01Id);
    bool (*layer_reset)(void *,MarvelStage01Id);
    bool (*hide_collision_tile)(void *,MarvelStage01Id);
} MarvelNativePlayfieldBoot;

/* Cooked non-editor Playfield.Init. Both true ColorOverlayGameObject rows
 * must already be owned by the Playfield from its native construction. */
bool marvel_stock_native_playfield_init(MarvelStockActorList *,const MarvelStockActorListOps *,
                                        const MarvelNativeLayerBoot *,const MarvelNativePlayfieldBoot *);
bool marvel_stock_native_playfield_reset(MarvelStockActorList *,const MarvelStockActorListOps *,
                                         const MarvelNativeLayerBoot *,const MarvelNativePlayfieldBoot *);
typedef struct MarvelNativeStagePlayfield {
    MarvelStockActorList *list;
    const MarvelStockActorListOps *mutations;
    const MarvelNativeLayerBoot *objects;
    const MarvelNativePlayfieldBoot *playfield;
} MarvelNativeStagePlayfield;
/* Call from native Stage01Ops.step for the two exact Playfield visits;
 * all other stage steps are intentionally rejected here. */
bool marvel_stock_stage_playfield_step(const MarvelNativeStagePlayfield *,MarvelStage01Step);
#endif
