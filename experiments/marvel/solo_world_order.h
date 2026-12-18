#ifndef MARVEL_SOLO_WORLD_ORDER_H
#define MARVEL_SOLO_WORLD_ORDER_H

#include <stdbool.h>

/* A source-order dispatcher. Callbacks perform actual state changes, contacts
 * and ownership. The dispatcher neither constructs a scene nor chooses waves,
 * collision pairs, actors or attack outcomes. */
typedef enum MarvelWorldPhase {
    MARVEL_FRAME_RENDER_CLOCK, MARVEL_FRAME_SAVES, MARVEL_FRAME_ACHIEVEMENTS,
    MARVEL_FRAME_FOCUS, MARVEL_FRAME_UNCHANGED, MARVEL_FRAME_CHANGED,
    MARVEL_FIXED_INPUT_DEVICES, MARVEL_FIXED_INPUT_ACTIONS,
    MARVEL_FIXED_CONTEXT_MANAGER, MARVEL_FIXED_PLATFORM, MARVEL_FIXED_PLAYER_MANAGER,
    MARVEL_FRAME_STORE, MARVEL_FRAME_AUDIO, MARVEL_FRAME_NETWORK_PUMP, MARVEL_FRAME_GAME_INFO,

    MARVEL_SCENE_RESET_CACHE_AND_RESET_FLAG, MARVEL_SCENE_FREEZE_AUDIO_ON,
    MARVEL_SCENE_FREEZE_ONLY_LAYERS, MARVEL_SCENE_FREEZE_ONLY_HUD,
    MARVEL_SCENE_FREEZE_AUDIO_OFF, MARVEL_SCENE_CONTEXT, MARVEL_SCENE_TEST_READY,
    MARVEL_SCENE_PLAYFIELD_TICK, MARVEL_SCENE_PAUSED_CAMERA_HUD,
    MARVEL_SCENE_HUD, MARVEL_SCENE_LATCH_TILE_FREEZE,
    MARVEL_SCENE_PLAYFIELD_POST_TICK, MARVEL_SCENE_CAMERA_UPDATE_POSITION,
    MARVEL_SCENE_DAMAGE_DISPLAY, MARVEL_SCENE_REFRESH_CAMERA_VIEWS,
    MARVEL_SCENE_SPAWN_AND_PRUNE_PLAYERS, MARVEL_SCENE_CUTSCENE_LOCK_CLEANUP,
    MARVEL_SCENE_CUTSCENE_LOCK_FAILSAFE, MARVEL_SCENE_APPLY_REQUESTED_RESET,
    MARVEL_SCENE_INFO_POST_TICK,

    MARVEL_LAYER_INITIALIZE_AND_LOAD, MARVEL_LAYER_CAPTURE_TICK_ORDER,
    MARVEL_LAYER_PRE_TICK_CAPTURED, MARVEL_LAYER_TICK_CAPTURED,

    MARVEL_BODY_CAPTURE_CACHE, MARVEL_BODY_TICK_ALL, MARVEL_BODY_TEST_CAMERA,
    MARVEL_BODY_TEST_PLAYFIELD_FIRST, MARVEL_BODY_TICK_LINKS, MARVEL_BODY_TEST_PAIRS,
    MARVEL_BODY_TEST_PLAYFIELD_AGAIN, MARVEL_BODY_TICK_FALLTHROUGH,
    MARVEL_BODY_SYNC_LINKED_OWNERS, MARVEL_BODY_POST_TICK_ALL,
    MARVEL_ATTACK_VISIT_LIVE_BOXES
} MarvelWorldPhase;

typedef bool (*MarvelWorldDispatch)(void *, MarvelWorldPhase, float);

typedef struct MarvelFixedClock {
    float accumulator;
} MarvelFixedClock;

typedef struct MarvelSceneClocks {
    float speed_ratio, freeze_remaining;
    bool paused, active, has_playfield, ready, joining_or_networked;
    bool freeze_hud_opt_in, camera_force_reset;
} MarvelSceneClocks;

typedef bool (*MarvelSceneReadClocks)(void *, MarvelSceneClocks *);
typedef bool (*MarvelSceneWriteFreeze)(void *, float);

typedef struct MarvelSoloSceneOps {
    MarvelWorldDispatch phase;
    MarvelSceneReadClocks read;
    MarvelSceneWriteFreeze write_freeze;
    unsigned local_seats;
} MarvelSoloSceneOps;

/* Call with measured elapsed on each engine update, initialized local runtime.
 * The ContextManager callback may or may not invoke the active scene. */
bool marvel_fixed_clock_update(MarvelFixedClock *clock, float elapsed,
                               MarvelWorldDispatch phase, void *ctx);

/* Called by the real ContextManager only when it dispatches the active scene.
 * Within PLAYFIELD_TICK the game-specific layer adapter calls the layer helper
 * at the actual GameObjectLayer slot, not as an extra global actor tick. */
bool marvel_solo_scene_tick(const MarvelSoloSceneOps *ops, void *ctx, float raw_dt);
bool marvel_game_object_layer_tick(MarvelWorldDispatch phase, void *ctx, float scaled_dt);

/* Narrow helper for the ordinary light attack backbuffer. Other action buffers
 * and attack triggers remain owned by Player. executed on normal Player.Tick or
 * Player.TickFreezeFrame with the current (already-subtracted) scene timer. */
typedef struct MarvelLightBuffer {
    float ttl, hold;
    bool force_release_hold;
} MarvelLightBuffer;

void marvel_light_buffer_update(MarvelLightBuffer *s, float dt, float ttl_on_edge,
                                float live_scene_freeze, bool cutscene_locked,
                                bool controller, bool edge, bool triggered);

/* Source 3D ground history, not a heightmap substitute or latest-Z check.
 * effective_enabled includes the actual body/scene/displacement availability.
 * Use before the actor FSM with contact retained since the previous pass. */
void marvel_ground_history_tick(float *time_off_ground, float scaled_dt,
                                 bool effective_enabled, float previous_playfield_z,
                                 bool fall_through, float velocity_z);
bool marvel_ground_history_is_on(float time_off_ground, bool effective_enabled,
                                  float velocity_z);

/* Ordinary Freezable clock/command ordering. Caller owns actual art,
 * body state and eligibility; source freeze can pause art later than motion.
 * Apply these returned commands at the call site, not after all actors. */
typedef struct MarvelActorFreeze {
    float remaining, ignore_remaining;
    bool just_started, wait_for_frame;
} MarvelActorFreeze;

enum MarvelFreezeCommand {
    MARVEL_FREEZE_ACCEPTED=1u<<0, MARVEL_FREEZE_MOTION_OFF=1u<<1,
    MARVEL_FREEZE_ART_PAUSE=1u<<2, MARVEL_FREEZE_MOTION_ON=1u<<3,
    MARVEL_FREEZE_ART_RESUME=1u<<4
};

unsigned marvel_actor_freeze_start(MarvelActorFreeze *s,float duration,bool bypass_ignore,
                                  bool has_body,bool clip_limits_frames,bool current_frame_allowed);
unsigned marvel_actor_freeze_tick(MarvelActorFreeze *s,float scaled_dt,bool has_body,
                                 bool clip_limits_frames,bool current_frame_allowed);
bool marvel_actor_freeze_can_hit_new_victim(const MarvelActorFreeze *s);

#endif
