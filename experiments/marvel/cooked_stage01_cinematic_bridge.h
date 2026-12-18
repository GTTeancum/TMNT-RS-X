#ifndef MARVEL_STAGE01_CINEMATIC_BRIDGE_H
#define MARVEL_STAGE01_CINEMATIC_BRIDGE_H

#include "cooked_story_stage01.h"
#include "cooked_cutscene_actions_live.h"

typedef enum MarvelNYCutPlayerPhase {
    MARVEL_NY_CUT_PLAYER_IDLE=0, MARVEL_NY_CUT_PLAYER_PLAYING=1,
    MARVEL_NY_CUT_PLAYER_FINISHED=2, MARVEL_NY_CUT_PLAYER_UNINITIALIZED=255
} MarvelNYCutPlayerPhase;

typedef struct MarvelNYCutPlayerView {
    MarvelNYCutPlayerPhase phase;
    bool authority, can_start_without_authority, network_host_synched, host_send_end;
    bool audio_initialized, editor, step_playing, force_paused, can_send_lock;
    /* forced_spawn_skips = native ForcedSpawnPos != Zero && opt-in flag. */
    bool forced_spawn_skips, stage_intro_disabled, start_active, start_on_reset;
    bool wait_override_present, wait_override;
    MarvelStage01Id active_scene;
    float time, client_failsafe;
} MarvelNYCutPlayerView;

typedef struct MarvelNYCutPlayerOps {
    void *ctx;
    bool (*view)(void *,MarvelStage01Id,MarvelNYCutPlayerView *);
    /* Actual conditional ApplyLockIfLevelStartCutscene: not editor,
     * Scene.Active exists, StartActive, ForcedSpawnPos==Zero, CanSendLock. */
    bool (*apply_level_start_spawner_lock)(void *,MarvelStage01Id);
    bool (*set_failsafe)(void *,MarvelStage01Id,float);
    bool (*base_reset)(void *,MarvelStage01Id);
    bool (*fade_reset)(void *,MarvelStage01Id);
    bool (*publish_cut_lock_flag)(void *,MarvelStage01Id,bool);
    bool (*set_time)(void *,MarvelStage01Id,float);
    bool (*disable_active_and_start_active)(void *,MarvelStage01Id);
    bool (*set_force_network_sync)(void *,MarvelStage01Id,bool);
    /* Publish the real FSM field, including its native previous convention.
     * No virtual state code: this bridge is the state-dispatch owner. */
    bool (*publish_state)(void *,MarvelStage01Id,MarvelNYCutPlayerPhase,bool reset);
    bool (*set_background_black)(void *,MarvelStage01Id);
    bool (*base_tick)(void *,MarvelStage01Id,float);
    bool (*scene_ready)(void *,MarvelStage01Id,bool *);
    bool (*fade_tick)(void *,MarvelStage01Id,float);
} MarvelNYCutPlayerOps;

typedef struct MarvelNYCutPlayerBridge {
    MarvelNYCutProgram *program;
    const MarvelNYCutOps *inner;
    const MarvelNYCutPlayerOps *outer;
    bool reset_done, failed;
} MarvelNYCutPlayerBridge;

/* Each bridge corresponds to one actual initialized CutscenePlayer. Use
 * this bridge OR the existing stage01_intro FSM/iterator, never both. */
bool marvel_ny_cut_player_reset(MarvelNYCutPlayerBridge *);
bool marvel_ny_cut_player_tick(MarvelNYCutPlayerBridge *,float dt);

typedef struct MarvelNYIllustrationTickOps {
    void *ctx;
    bool (*menu_base_tick)(void *,MarvelStage01Id,float);
    bool (*dialog_tick)(void *,MarvelStage01Id,float);
    bool (*disconnect_on_start_if_set)(void *,MarvelStage01Id);
    bool (*owns_cutscene_player)(void *,MarvelStage01Id context,MarvelStage01Id actor);
    bool (*hold_to_skip_tick)(void *,MarvelStage01Id,float);
} MarvelNYIllustrationTickOps;

/* Only for actual CutsceneContext.Tick while the story bridge owns its
 * ticket. Story observe_illustration_tail reads this native published FSM
 * and actual Active/input AFTER these operations. Use no other Tick here. */
bool marvel_ny_illustration_context_tick(MarvelNYStoryStartup *,MarvelStage01Id,
    const MarvelNYIllustrationTickOps *,MarvelNYCutPlayerBridge *,float dt);

typedef struct MarvelNYCutSceneReadyOps {
    void *ctx;
    size_t (*seat_count)(void *);
    bool (*seat_at)(void *,size_t,MarvelStage01Id *);
    bool (*roster_ready)(void *,MarvelStage01Id seat,bool *);
    bool (*get_player)(void *,MarvelStage01Id scene,MarvelStage01Id seat,MarvelStage01Id *);
    bool (*player_ready)(void *,MarvelStage01Id live_player,bool *);
} MarvelNYCutSceneReadyOps;

/* Actual Scene.IsReadyForCutsceneLock. A ready seat NOT YET SPAWNED does
 * count; do not confuse this with Scene.Ready or normal spawn admission. */
bool marvel_ny_cinematic_scene_ready(const MarvelNYCutSceneReadyOps *,
                                    MarvelStage01Id scene,bool *);

typedef struct MarvelNYCutSpawnBridge {
    void *ctx;
    bool (*active_scene)(void *,MarvelStage01Id *);
    /* Select SpawnOps for exactly this current scene's registry/seat map. */
    bool (*get_scene_spawner)(void *,MarvelStage01Id,MarvelNYSpawnOps *);
} MarvelNYCutSpawnBridge;

/* Fits MarvelNYCutOps.spawn_player. The true failed native admission
 * result is discarded by SpawnPlayerCutsceneAction; failure to carry out
 * an admitted spawn is an adapter error. PlayerCast re-resolves outside. */
bool marvel_ny_cinematic_spawn_player(void *,MarvelStage01Id seat,
                                        const float xyz[3],bool at_spawn,bool force);

#endif
