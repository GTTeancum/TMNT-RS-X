#ifndef MARVEL_STAGE01_ARRIVAL_H
#define MARVEL_STAGE01_ARRIVAL_H

#include "stage01_boot.h"

enum {
    MARVEL_NY_ENEMY_HIDDEN = 0, MARVEL_NY_ENEMY_WAIT_CAM = 1,
    MARVEL_NY_ENEMY_WAIT_VISIBILITY = 2, MARVEL_NY_ENEMY_SPAWNING = 3,
    MARVEL_NY_ENEMY_PENDING = 4, MARVEL_NY_ENEMY_ROAMING = 5,
    MARVEL_NY_ENEMY_IDLE = 7
};

typedef struct MarvelNYArrivalView {
    bool authority, dead, entered_combat, ignore_spawn_physics;
    bool has_attached_spawner;
    bool sequence_exists, in_pre_spawn, sequence_done, outer_state_changed;
} MarvelNYArrivalView;

typedef enum MarvelNYArrivalEffect {
    MARVEL_NY_RECORD_CAMERA_SENDER,
    MARVEL_NY_SEQUENCE_RESET, MARVEL_NY_SEQUENCE_PREPARE,
    MARVEL_NY_SEQUENCE_START_POST, MARVEL_NY_SEQUENCE_STOP,
    MARVEL_NY_SEQUENCE_INTERRUPT, MARVEL_NY_SEQUENCE_NESTED_IDLE,
    MARVEL_NY_CHANGE_OUTER_SPAWNING, MARVEL_NY_CHANGE_OUTER_IDLE,
    MARVEL_NY_AWAKE_ACTOR, MARVEL_NY_DISABLE_BODY,
    MARVEL_NY_ENABLE_BODY, MARVEL_NY_ENTER_COMBAT
} MarvelNYArrivalEffect;

typedef struct MarvelNYArrivalOps {
    void *world;
    bool (*view)(void *, MarvelStage01Id actor, MarvelNYArrivalView *);
    /* Actual effects on the one registered Enemy. ChangeOuter effects call
     * native FSM Exit/Enter synchronously. Sequence starts use the owned
     * typed BugOnWall/Dropin_NoWait/RunIn actions, not fixed timer scripts. */
    bool (*effect)(void *, MarvelStage01Id actor, MarvelNYArrivalEffect,
                   MarvelStage01Id related);
    bool (*sequence_tick)(void *, MarvelStage01Id actor, float dt);
} MarvelNYArrivalOps;

/* Specialized suffix of Enemy.ProcessMessage(#36) only for this bounded
 * authoritative local block-owned Enemy. Caller first runs Character base
 * recipient, verifies real CameraBlockTrigger sender, and retains wave lease
 * and reset/post-reset order. False = unsupported/missing native contract. */
bool marvel_ny_bug_trigger36(const MarvelNYArrivalOps *, MarvelStage01Id actor,
                             MarvelStage01Id real_camera_block);
bool marvel_ny_bug_wait_enter(const MarvelNYArrivalOps *, MarvelStage01Id actor);
bool marvel_ny_bug_wait_exit(const MarvelNYArrivalOps *, MarvelStage01Id actor);
bool marvel_ny_bug_spawning_enter(const MarvelNYArrivalOps *, MarvelStage01Id actor);
bool marvel_ny_bug_spawning_tick(const MarvelNYArrivalOps *, MarvelStage01Id actor, float dt);
bool marvel_ny_bug_spawning_exit(const MarvelNYArrivalOps *, MarvelStage01Id actor);

typedef struct MarvelNYCombatCandidate {
    MarvelStage01Id actor;
    uint64_t player_id; /* native PlayerInfo.PlayerID, not face-button/controller index */
    float x, y;
    bool native_active_player_object, dead, ko_state, ring_full, grabbed;
} MarvelNYCombatCandidate;

/* SDK-neutral Enemy.UpdateTarget candidate selection. Input array preserves the
 * native scene's Player dictionary/list enumeration, not the objectsToTick
 * snapshot. Implement only first non-strafe ordinary targeting. Caller does
 * actual SetTarget/old ring release and keeps attack selection separate. */
MarvelStage01Id marvel_ny_bug_pick_target(const MarvelNYCombatCandidate *ordered,
                                         size_t count, float bug_x, float bug_y,
                                         bool cheat_no_target);

typedef struct MarvelNYLightInputView {
    bool cutscene_owner, freeze_window, controller_present, main_hud_paused;
    bool active_player_object, attack_just_triggered, attack_triggered;
} MarvelNYLightInputView;

/* Original Player.UpdateBackBuffers prefix and attack branch. It updates all
 * buffers' common clock, then only the Light action (index 0). The caller
 * subsequently handles native Power/Special/Jump/etc unless the cutscene
 * owner caused early exit. Native UpdateBuffers must not be called twice. */
bool marvel_ny_player_light_buffer_clock(float *buffers, size_t count,
        float *hold_timer, bool *force_release_hold, MarvelNYLightInputView,
        float dt, float configured_input_back_buffer);

typedef enum MarvelNYLightOutcome {
    MARVEL_NY_LIGHT_DEFER_OTHER_BRANCHES, MARVEL_NY_LIGHT_MOVE_AFTER_REJECT,
    MARVEL_NY_LIGHT_ENTERED_ATTACK, MARVEL_NY_LIGHT_ADAPTER_ERROR
} MarvelNYLightOutcome;

typedef struct MarvelNYLightOps {
    void *world;
    bool (*resolve_standard_attack)(void *, MarvelStage01Id player, int combo_step,
                                    MarvelStage01Id *result);
    bool (*try_consume_energy)(void *, MarvelStage01Id player,
                               MarvelStage01Id attack, bool *accepted);
    bool (*reset_combo_step)(void *, MarvelStage01Id player);
    bool (*enter_state_11)(void *, MarvelStage01Id player);
} MarvelNYLightOps;

/* Call only at the existing game's Idle action priority after earlier Swap/
 * Dodge/Rise/Launch/Fall/Jump checks. If rejected after a light request,
 * StateIdle takes movement instead of falling through to Power and Special. */
MarvelNYLightOutcome marvel_ny_player_light_request(const MarvelNYLightOps *,
        MarvelStage01Id actor, float *light_buffer, float swap_buffer,
        bool authority, bool knocked_out, bool room_exit, bool has_control,
        bool spawn_dropping, int combo_step);

#endif
