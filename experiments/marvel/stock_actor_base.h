#ifndef MARVEL_STOCK_ACTOR_BASE_H
#define MARVEL_STOCK_ACTOR_BASE_H
#include "cooked_stage01_catalog.h"
#include "stock_displacement.h"
#include "stock_scene_registry.h"
#include "stock_actor_fsm.h"
#include "stock_game_object_layer.h"

typedef struct MarvelStockActorBase {
    const MarvelStage01TypedActor *authored;
    MarvelStage01Id id;
    MarvelCookedGuid live_guid;
    MarvelStockSceneRegistry *scene_registry;
    MarvelRingPoint initial_position,position,animation_offset;
    float animator_position_x,animator_position_y;
    bool dirty,is_base_scene_object,just_regained_focus;
    float sector_x,sector_y;
    bool start_active,active,activate_by_screen,flip,disposed,initialized;
    bool has_body,has_actor_seed,face_right_on_start;
    bool animation_on_start,reenable_messages_on_play,animation_enabled;
    MarvelRingRect collision_box;
    int camera_x_offset,camera_y_offset;
    MarvelCookedBytes animation_set_path;
    MarvelSoloBody body;
    MarvelStockDisplacement displacement;
    MarvelStockFsm fsm;
} MarvelStockActorBase;

typedef enum MarvelStockActorBaseStep {
    MAS_CREATE_BODY,MAS_REGISTER_FSM_STATES,MAS_INIT_OBJECT_DEFAULTS,MAS_INIT_ANIMATOR_AND_MESSAGES,
    MAS_RESET_PERSISTABLE,MAS_SET_ACTIVE,MAS_SET_HORIZONTAL_FLIP,MAS_CLEAR_NETWORK_LINK_AND_DYNAMIC_PRIORITY,
    MAS_CLEAR_HIT_HISTORY_HANDOFF,MAS_SET_ACTUAL_POSITION,MAS_INVALIDATE_ACTUAL_COLLISION,
    MAS_RESET_ANIMATOR,MAS_RESET_VISIBILITY,MAS_SYNC_INITIAL_ANIMATOR_POSITION_COLOR,
    MAS_RESET_LINKED_BODY,MAS_INVALIDATE_BODY_AND_OBJECT
} MarvelStockActorBaseStep;
typedef bool (*MarvelStockActorBaseEffect)(void *,MarvelStockActorBase *,MarvelStockActorBaseStep);

bool marvel_stock_actor_seed(MarvelStockActorBase *,const MarvelStage01TypedCatalog *,
                             const MarvelStage01TypedActor *,MarvelStage01Id);
typedef struct MarvelStockIdentityOps {
    void *ctx;
    bool (*new_guid)(void *,MarvelCookedGuid *);
    bool (*get_actor)(void *,MarvelStage01Id,MarvelStockActorBase **);
    void (*live_collision)(void *,const MarvelStockActorBase *,MarvelCookedGuid);
} MarvelStockIdentityOps;

bool marvel_stock_actor_get_id(MarvelStockActorBase *,const MarvelStockIdentityOps *,MarvelCookedGuid *);
bool marvel_stock_actor_set_id(MarvelStockActorBase *,const MarvelStockIdentityOps *,MarvelCookedGuid);
bool marvel_stock_actor_scene_set_live(MarvelStockActorBase *,MarvelStockSceneRegistry *,
                                      const MarvelStockIdentityOps *);
bool marvel_stock_actor_scene_set(MarvelStockActorBase *,MarvelStockSceneRegistry *);
/* The ordinary base virtual chain, using the actual current AnimationOffset
 * and shared rigid position setter. Source-only; special derived setters
 * must still run their real overrides. */
bool marvel_stock_actor_base_set_position(MarvelStockActorBase *,MarvelRingPoint);
typedef enum MarvelStockLayerGateClass {
    MARVEL_LAYER_GATES_GAME_OBJECT, MARVEL_LAYER_GATES_CAMERA,
    MARVEL_LAYER_GATES_CAMERA_BLOCK, MARVEL_LAYER_GATES_CUTSCENE_NODE,
    MARVEL_LAYER_GATES_CUTSCENE_PLAYER, MARVEL_LAYER_GATES_AUTO_SCROLL_ARRANGEMENT,
    MARVEL_LAYER_GATES_AUTO_SCROLL_CONTROLLER
} MarvelStockLayerGateClass;
/* Applies to source-confirmed class ancestry and normal Scene2d only.
 * Actual class identification precedes dispatch; no guessed classification. */
bool marvel_stock_actor_layer_state(const MarvelStockActorBase *,MarvelStockLayerGateClass,
                                    MarvelStockLayerActorState *);
typedef bool (*MarvelStockReadPosition)(void *,MarvelStage01Id,MarvelRingPoint *);
bool marvel_stock_game_object_base_post(MarvelStockActorBase *,void *,MarvelStockReadPosition,
                                        float sector_width,float sector_height);
bool marvel_stock_actor2d_init(MarvelStockActorBase *,MarvelStockActorBaseEffect,void *);
bool marvel_stock_actor2d_reset(MarvelStockActorBase *,bool is_visibility_activation_group,
                                 MarvelStockActorBaseEffect,void *);
#endif
