#ifndef MARVEL_NEXT_SCENE_BLOCK_H
#define MARVEL_NEXT_SCENE_BLOCK_H

#include "next_camera_wave.h"
#include "next_eat_garbage.h"
#include "next_enviro_city.h"
#include "next_run_spawn.h"

typedef uint64_t MarvelNextSceneId; /* nonzero, stable, generation-aware registry handle */
typedef enum MarvelNextObjectClass {
    MARVEL_NEXT_OBJ_ENEMY, MARVEL_NEXT_OBJ_CUTSCENE,
    MARVEL_NEXT_OBJ_PROP, MARVEL_NEXT_OBJ_BLOCK
} MarvelNextObjectClass;

typedef enum MarvelNextWorldOp {
    MARVEL_NEXT_RESET_ACTOR, MARVEL_NEXT_POST_RESET_ACTOR,
    MARVEL_NEXT_SET_START_ACTIVE, MARVEL_NEXT_SET_ACTIVE,
    MARVEL_NEXT_ACTOR_CHANGE_SPAWNING,
    MARVEL_NEXT_ACTOR_CAMERA_SENDER,
    MARVEL_NEXT_BLOCK_ZERO_WANDER,
    /* These two apply the native block state only. This module separately
     * issues Active entry #21, Active exit #22 and other Done callbacks. */
    MARVEL_NEXT_BLOCK_ACTIVE_FSM,
    MARVEL_NEXT_BLOCK_DONE_FSM,
    MARVEL_NEXT_SCENE_PLAY_MUSIC_NON_BOSS
} MarvelNextWorldOp;

typedef struct MarvelNextMemberView {
    bool resolved, active, start_active, authority;
    bool enemy_active_in_wave;
} MarvelNextMemberView;

/* Actual scene router supplies native asset/animator/collision/controller/FSM
 * behavior. No operation here is allowed to synthesize an effect completion.
 * ChangeState and PostReset effects invoke source actor hooks synchronously.
 * A binding can be initialized before the normal ordered PostReset pass. */
struct MarvelNextSceneBlock;
typedef struct MarvelNextSceneOps {
    void *world;
    bool (*resolve)(void *, const char *authored_guid, MarvelNextObjectClass,
                    MarvelNextSceneId *out);
    bool (*member)(void *, MarvelNextSceneId, MarvelNextMemberView *);
    bool (*enemy)(void *, MarvelNextSceneId, MarvelEatActorView *);
    bool (*prop)(void *, MarvelNextSceneId, bool *frozen, bool *authority);
    /* Vanilla preceding base receiver, not the composed specialized callback.
     * For Enemy, this means Character.ProcessMessage, not Enemy again; for
     * Enviro #35/#36/#37, CutscenePlayer only forwards to GameObject2d. */
    bool (*base_message)(void *, MarvelNextSceneId receiver,
        MarvelNextSceneId sender, uint8_t message, uint8_t value);
    bool (*set_wave_index)(void *, MarvelNextSceneId block, int source_wave_index);
    bool (*global_message)(void *, MarvelNextSceneId sender, uint8_t message);
    bool (*world_effect)(void *, MarvelNextSceneId, MarvelNextWorldOp,
                         MarvelNextSceneId related, bool enabled);
    bool (*run_effect)(void *, MarvelNextSceneId, MarvelRunEffect);
    bool (*eat_effect)(void *, MarvelNextSceneId, MarvelEatEffect);
    bool (*prop_effect)(void *, MarvelNextSceneId, MarvelGarbageEffect);
    /* Parsed owned source data and actual live audio/roster/base-actor hooks.
     * bind_env uses the authored clip asset, not generated stub state. */
    bool (*env_data)(void *, MarvelNextSceneId, MarvelEnviroData *);
    bool (*env_ops)(void *, MarvelNextSceneId, MarvelEnviroOps *);
} MarvelNextSceneOps;

typedef enum MarvelNextActorPhase {
    MARVEL_NEXT_SCENE_RESET, /* genuine initial object Reset, not a Tick */
    MARVEL_NEXT_CAM_WAIT_ENTER, MARVEL_NEXT_CAM_WAIT_EXIT,
    MARVEL_NEXT_HIDDEN_ENTER, MARVEL_NEXT_HIDDEN_EXIT,
    MARVEL_NEXT_SPAWNING_ENTER, MARVEL_NEXT_SPAWNING_EXIT,
    MARVEL_NEXT_OUTER_TICK,
    MARVEL_NEXT_NESTED_TICK, /* immediately after Character.Tick */
    MARVEL_NEXT_OUTER_POST,  /* before Actor2d's body position sync */
    MARVEL_NEXT_NESTED_POST /* after Actor2d/Character.PostTick */
} MarvelNextActorPhase;

enum { MARVEL_NEXT_INELIGIBLE_ROWS = 4, MARVEL_NEXT_RUN_COUNT = 5 };

typedef struct MarvelNextSceneBlock {
    MarvelNextSceneOps ops;
    MarvelNextCameraWave wave;
    MarvelEatGarbageBug eat;
    MarvelGarbageProp garbage;
    MarvelEnviroCity enviro;
    MarvelRunSpawn run[MARVEL_NEXT_RUN_COUNT];
    MarvelNextSceneId id[MARVEL_NEXT_ROLE_COUNT], inactive[MARVEL_NEXT_INELIGIBLE_ROWS];
    MarvelNextSceneId block_id, garbage_id;
    bool bound, post_reset, in_block_tick, native_done, fault;
} MarvelNextSceneBlock;

/* Binder resolves seven eligible actors, four known inactive tier-alternates
 * (still receive #35/#37), existing Garbage_002 and actual CamBlock_01 owner.
 * Clear and rebind for real scene reload/generation, never for new rows. */
bool marvel_next_scene_bind(MarvelNextSceneBlock *, MarvelNextSceneOps,
                             const MarvelNextRowConfig *, size_t row_count);
bool marvel_next_scene_block_post_reset(MarvelNextSceneBlock *, MarvelNextSceneId block,
                                        bool authority);
/* Actual StateActivating.Enter only (local, no host replication). */
bool marvel_next_scene_block_activating_enter(MarvelNextSceneBlock *, MarvelNextSceneId block);
/* Call from normal ordered CamBlock_01.Tick, supplying the real activation
 * gate and matched current camera owner after source camera/path logic. */
bool marvel_next_scene_block_tick(MarvelNextSceneBlock *, MarvelNextSceneId block,
                                  MarvelNextCameraGate, float dt, MarvelNextAdmission *out);

/* Scene ordered phase callbacks. World handles all common Actor2d/Character
 * and presence/scheduler work around these hooks, not this component. For
 * hidden initial waiting the original stop/resume animation, shadow, body and
 * hurt toggles remain in world's real base state handlers. */
bool marvel_next_scene_actor_phase(MarvelNextSceneBlock *, MarvelNextSceneId,
                                    MarvelNextActorPhase, float dt);
/* Only the authored Enviro receiver here. #11 enables its real Active flag
 * after ordinary GameObject2d.ProcessMessage; does not tick or start it. */
bool marvel_next_scene_enviro_message(MarvelNextSceneBlock *, MarvelNextSceneId receiver,
    MarvelNextSceneId sender, uint8_t message, uint8_t value);

/* Actual accepted local damage result of Garbage_002, during separate
 * attack-box collision pass. Others are not touched. World supplies the
 * actual pending hit record and resolved DamageTaker death flag. */
bool marvel_next_scene_garbage_result(MarvelNextSceneBlock *, MarvelNextSceneId,
                                      int result_kind, bool damage_taker_dead);

bool marvel_next_scene_block_done(const MarvelNextSceneBlock *, MarvelNextSceneId);

#endif
