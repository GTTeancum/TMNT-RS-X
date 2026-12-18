#ifndef MARVEL_STAGE01_LIVE_H
#define MARVEL_STAGE01_LIVE_H

#include "stage01_boot.h"

typedef enum MarvelStage01LiveMessage {
    MARVEL_NY_CUTSCENE_LOCK = 15, MARVEL_NY_CUTSCENE_UNLOCK = 16,
    MARVEL_NY_BOSS_CUTSCENE_LOCK = 30
} MarvelStage01LiveMessage;

typedef struct MarvelStage01CamView {
    MarvelStage01Id owner, current_cutscene, queue_head;
    float path_ratio, head_ratio;
    int head_trigger_point;
    bool authority, owner_done, cheat_blocks, takeover;
} MarvelStage01CamView;

typedef struct MarvelStage01CameraOps {
    void *world;
    bool (*base_tick)(void *, MarvelStage01Id camera, float dt);
    bool (*view)(void *, MarvelStage01Id camera, MarvelStage01CamView *out);
    /* Invoke stock CameraBlockTrigger::TriggerBlock for the actual queued
     * object. True means invocation succeeded, independent of admission.
     * Rejected candidates are also removed. */
    bool (*try_trigger_block)(void *, MarvelStage01Id queued);
    bool (*remove_queue_head)(void *, MarvelStage01Id camera, MarvelStage01Id queued);
    /* Owner remains attached during the source closest-path and group-target
     * updates. This callback then clears ownership (OnCamBlockCleared). */
    bool (*clear_owned_block)(void *, MarvelStage01Id camera, MarvelStage01Id expected_owner);
    /* Caller forwarded GameObject2d.ProcessMessage before our message hook.
     * Cast to ICutsceneController natively; otherwise clear the pointer. */
    bool (*set_cutscene_sender)(void *, MarvelStage01Id camera, MarvelStage01Id sender);
    /* #16 takeover path: reset line-drag ratio, republish current & previous
     * position on path and ratio using current center, zero current speed. */
    bool (*reproject_after_takeover)(void *, MarvelStage01Id camera);
    bool (*clear_cutscene_sender)(void *, MarvelStage01Id camera);
    bool (*clear_force_reset)(void *, MarvelStage01Id camera);
    bool (*base_update_position)(void *, MarvelStage01Id camera, float scene_dt);
} MarvelStage01CameraOps;

/* Actor pass and Scene's after-physics camera pass are different clocks.
 * These replace only the specific camera overrides for local Story. */
bool marvel_stage01_camera_tick(const MarvelStage01CameraOps *, MarvelStage01Id camera, float scene_dt);
bool marvel_stage01_camera_message(const MarvelStage01CameraOps *, MarvelStage01Id camera,
                                   MarvelStage01Id sender, uint8_t message);
bool marvel_stage01_camera_position(const MarvelStage01CameraOps *, MarvelStage01Id camera,
                                     float scene_dt);

typedef struct MarvelStage01ActivationView {
    MarvelStage01Id current_camera; /* actual current BeatEmUpCamera, zero if absent */
    float left_before_start;       /* actual block local timer, seconds */
    bool authority, managed_manually, auto_scroll, ignore_waypoints;
    bool center_in_activation_rectangle, path_ratio_equals_midpoint;
} MarvelStage01ActivationView;

typedef struct MarvelStage01ActivationOps {
    void *world;
    bool (*view)(void *, MarvelStage01Id block, MarvelStage01ActivationView *);
    bool (*set_timer)(void *, MarvelStage01Id block, float remaining);
    bool (*wave_content_empty)(void *, MarvelStage01Id block);
    bool (*set_wave_cursor)(void *, MarvelStage01Id block, int cursor);
    /* Execute the native wave selector and authored group dispatch; zero rows
     * are different from an operation failing. Never append a second copy. */
    bool (*start_wave)(void *, MarvelStage01Id block, bool *selected);
    /* Active enter publishes actual #21, native Done stays distinct from the
     * owning camera releasing on its actor tick. */
    bool (*change_active_or_done)(void *, MarvelStage01Id block, bool active);
} MarvelStage01ActivationOps;

/* Run only while the actual block FSM is Activating at its actor slot.
 * Entry from TriggerBlock initializes authority/difficulty/wander and timer;
 * this routine does not repeat Enter or wait for takeover to clear. */
bool marvel_stage01_block_activating_tick(const MarvelStage01ActivationOps *,
                                          MarvelStage01Id block, float scene_dt);

typedef struct MarvelStage01Seat {
    bool roster_ready;      /* native PlayerInfo.IsReadyForStartingCutscene */
    bool mapped_player;     /* current real Scene.GetPlayer(PlayerInfo), not PlayerCast cache */
    bool mapped_player_ready; /* native IPlayer.IsReadyForCutsceneLock */
} MarvelStage01Seat;

bool marvel_stage01_scene_ready_for_lock(const MarvelStage01Seat *, size_t);
/* Isolated tail of actual Player.StateCutscene Tick, after body/collision
 * synchronization with the real actor FSM. True requests FSM.ChangeState(5);
 * caller owns collision/invuln effects on entry and exit. */
bool marvel_stage01_player_unlock_tick(bool has_current_cutscene, float dt, float *native_timer);

typedef struct MarvelStage01IntroView {
    bool authority, can_start_without_authority, audio_initialized;
    bool force_paused, scene_present, scene_ready_for_lock;
} MarvelStage01IntroView;

typedef struct MarvelStage01ActionView {
    MarvelStage01Id id; /* genuine action, including actions with no cast */
    bool started, blocking, done;
} MarvelStage01ActionView;

typedef struct MarvelStage01IntroOps {
    void *world;
    bool (*base_tick)(void *, MarvelStage01Id intro, float dt);
    bool (*fade_tick)(void *, MarvelStage01Id intro, float dt);
    bool (*view)(void *, MarvelStage01Id intro, MarvelStage01IntroView *out);
    /* Obtain the real flattened action iterator for the current authored
     * chapter list, resolve all real PlayerCast, restore configured audio,
     * request Scene spawner owner and send #15. This callback must not start
     * any actions: the source loop below does that synchronously afterward. */
    bool (*start_prefix)(void *, MarvelStage01Id intro, bool *wait_until_ready,
                         bool *send_cutscene_lock);
    size_t (*action_count)(void *, MarvelStage01Id intro);
    bool (*action)(void *, MarvelStage01Id intro, size_t, MarvelStage01ActionView *);
    /* Own typed dispatch including real cast resolution/movement and spawn.
     * Every action after a completed blocking action is advanced in authored
     * order, including cues that don't move or block the camera. */
    bool (*action_start)(void *, MarvelStage01Id intro, MarvelStage01Id action);
    bool (*action_tick)(void *, MarvelStage01Id intro, MarvelStage01Id action, float dt);
    /* These callbacks iterate original Cast.Tick and Cast.PostTick in order. */
    bool (*cast_tick)(void *, MarvelStage01Id intro, float dt);
    bool (*cast_post)(void *, MarvelStage01Id intro);
    bool (*looping_sounds)(void *, MarvelStage01Id intro);
    /* Natural iterator exhaustion: real Cutscene.Stop(true), clears owner and
     * sends global #16 only if opted in. This does not mark outer FSM Finished. */
    bool (*stop_effect)(void *, MarvelStage01Id intro);
    bool (*enter_finished)(void *, MarvelStage01Id intro);
} MarvelStage01IntroOps;

typedef struct MarvelStage01Intro {
    MarvelStage01Id actor;
    size_t cursor, count;
    float time;
    unsigned phase;
    bool wait_until_ready, send_cutscene_lock, exhausted;
} MarvelStage01Intro;

/* Invoke after actual CutscenePlayer.Reset selected Idle for this authored
 * local Story path; caller owns base reset, assets and early spawner request. */
bool marvel_stage01_intro_init(MarvelStage01Intro *, MarvelStage01Id);
bool marvel_stage01_intro_tick(const MarvelStage01IntroOps *, MarvelStage01Intro *, float scene_dt);

#endif
