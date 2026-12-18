#ifndef MARVEL_NEXT_EAT_GARBAGE_H
#define MARVEL_NEXT_EAT_GARBAGE_H

#include "next_run_spawn.h" /* source floor correction and camera eligibility */
#include <stdbool.h>
#include <stdint.h>

/* Bounded solo Story route, one existing BugTrooperMelee_C1_01 identity. No
 * wave lease changes; no terrain, clip clock, collision or damage simulation. */
typedef enum MarvelEatClip {
    MARVEL_EAT_CLIP_OTHER, MARVEL_EAT_CLIP_PRE, MARVEL_EAT_CLIP_REACT,
    MARVEL_EAT_CLIP_UP, MARVEL_EAT_CLIP_APEX, MARVEL_EAT_CLIP_FALL,
    MARVEL_EAT_CLIP_LAND, MARVEL_EAT_CLIP_IDLE
} MarvelEatClip;
typedef enum MarvelEatAction {
    MARVEL_EAT_BEFORE_FIRST, MARVEL_EAT_MARKER, MARVEL_EAT_WAIT,
    MARVEL_EAT_JUMP, MARVEL_EAT_ACTIONS_DONE
} MarvelEatAction;
typedef enum MarvelEatNested {
    MARVEL_EAT_NONE, MARVEL_EAT_JUMP_FALL, MARVEL_EAT_LAND, MARVEL_EAT_IDLE
} MarvelEatNested;
typedef enum MarvelEatSignal {
    MARVEL_EAT_PROP_11, MARVEL_EAT_CAMERA_36
} MarvelEatSignal;
typedef enum MarvelEatDelivery {
    MARVEL_EAT_REJECTED_DEAD_OR_COMBAT, MARVEL_EAT_ACCEPTED
} MarvelEatDelivery;

typedef struct MarvelEatActorView {
    /* Ordinary scene state including collision mask, actual live geometry. */
    MarvelRunActorView body;
    MarvelEatClip clip;
    bool clip_finished, land_clip_exists;
    bool on_ground; /* source Actor2d.IsOnGround, not merely a point at Z=0 */
    bool in_outer_spawning;
    float source_fall_target_z; /* Enemy.SpawnActionFallTargetPosition */
} MarvelEatActorView;

typedef enum MarvelEatEffectKind {
    MARVEL_EAT_BODY_ENABLED, MARVEL_EAT_PLAYFIELD_ENABLED,
    MARVEL_EAT_UPDATE_SPAWN_FLOOR, /* enabled=true forces, even disabled/upward */
    MARVEL_EAT_REMEMBER_CAMERA_SENDER,
    MARVEL_EAT_CHANGE_OUTER_SPAWNING, MARVEL_EAT_SET_ACTIVE,
    MARVEL_EAT_RECOMPUTE_VISIBILITY, MARVEL_EAT_PLAY_CLIP,
    MARVEL_EAT_SET_POSITION, MARVEL_EAT_SET_VELOCITY_MAX_ACCEL,
    MARVEL_EAT_RESET_DISPLACEMENT_ALL, /* ResetSpeed, includes all factors */
    MARVEL_EAT_PASSIVE_SPEED, MARVEL_EAT_CLIENT_HIT_MOVEMENT,
    MARVEL_EAT_CLEAR_FALL_TARGET, MARVEL_EAT_IGNORE_REPLICATED_POSITION,
    MARVEL_EAT_REQUEST_IDLE, /* real ChangeState(7), not Pending(4) */
    MARVEL_EAT_INITIAL_ATTACK_COOLDOWN,
    MARVEL_EAT_ENABLE_CAMERA_COLLISION, MARVEL_EAT_COMBAT_TRIGGER,
    MARVEL_EAT_MARK_ENTERED_COMBAT
} MarvelEatEffectKind;

typedef struct MarvelEatEffect {
    MarvelEatEffectKind kind;
    MarvelEatClip clip;
    MarvelRunVec3 position, speed, max_speed, acceleration;
    bool enabled;
} MarvelEatEffect;

typedef struct MarvelEatEnvironment {
    void *actor;
    bool (*observe)(void *, MarvelEatActorView *);
    bool (*apply)(void *, MarvelEatEffect);
} MarvelEatEnvironment;

typedef struct MarvelEatGarbageBug {
    MarvelEatAction action;
    MarvelEatNested nested;
    float timer, previous_timer;
    bool pre_spawn, waiting_for_collision_update, playfield_disabled, fault;
} MarvelEatGarbageBug;

void marvel_eat_init(MarvelEatGarbageBug *);
bool marvel_eat_camera_wait_enter(MarvelEatGarbageBug *, const MarvelEatEnvironment *);
bool marvel_eat_camera_wait_exit(MarvelEatGarbageBug *, const MarvelEatEnvironment *);
/* Call after shared NPC ProcessMessage; adapter verifies authored sender and
 * target before delivery. Both 11 value0 and 36 go to the very same runtime
 * actor, carrying no new lease in this component. CHANGE_OUTER_SPAWNING must
 * perform real Exit/Enter synchronously, including same-state transitions. */
bool marvel_eat_deliver(MarvelEatGarbageBug *, const MarvelEatEnvironment *,
                        MarvelEatSignal, MarvelEatDelivery *);
bool marvel_eat_outer_enter(MarvelEatGarbageBug *, const MarvelEatEnvironment *);
bool marvel_eat_outer_tick(MarvelEatGarbageBug *, const MarvelEatEnvironment *, float dt);
bool marvel_eat_nested_tick(MarvelEatGarbageBug *, const MarvelEatEnvironment *);
/* Source order: outer PostTick floor adjustment, actual Actor2d body-position
 * sync, then Enemy nested PostTick fall-target rescue. */
bool marvel_eat_outer_post_tick(MarvelEatGarbageBug *, const MarvelEatEnvironment *);
bool marvel_eat_nested_post_tick(MarvelEatGarbageBug *, const MarvelEatEnvironment *);
bool marvel_eat_outer_exit(MarvelEatGarbageBug *, const MarvelEatEnvironment *);

/* Optional exact Actor2d ground clock for the 3D scene: it consumes collision
 * output from the previous physics/post phase. Let actor body supply these
 * inputs, not a timing estimate. */
bool marvel_eat_ground_clock(float *time_off_ground, float dt,
    bool has_scene_body, bool displacement_enabled, bool fall_through,
    float playfield_collision_z, float velocity_z);
bool marvel_eat_is_on_ground(float time_off_ground,
    bool has_scene_body, bool displacement_enabled, float velocity_z);

/* Garbage_002, distinct existing scene prop. Let damage/collision resolve an
 * actual AttackResult and HP first. This module does not apply a hit itself. */
typedef enum MarvelGarbageStage {
    MARVEL_GARBAGE_IDLE, MARVEL_GARBAGE_PREDEATH, MARVEL_GARBAGE_DEATH
} MarvelGarbageStage;
typedef struct MarvelGarbageProp {
    MarvelGarbageStage stage;
    float predeath_timer, local_timer;
    bool predeath_timer_present, fault;
} MarvelGarbageProp;
typedef enum MarvelGarbageEffectKind {
    MARVEL_GARBAGE_STORE_CURRENT_HIT, MARVEL_GARBAGE_HURT_ENABLED,
    MARVEL_GARBAGE_START_NORMAL_HIT, MARVEL_GARBAGE_UPDATE_NORMAL_HIT,
    MARVEL_GARBAGE_STOP_NORMAL_HIT, MARVEL_GARBAGE_FACE_HIT,
    MARVEL_GARBAGE_SHARED_PREDEATH_ENTER, MARVEL_GARBAGE_LATCH_INSTIGATOR,
    MARVEL_GARBAGE_SEND_TARGETED_11, /* synchronous #11 value0, never AddToWave */
    MARVEL_GARBAGE_FLASH_IF_CONFIGURED, MARVEL_GARBAGE_SHAKE_IF_CONFIGURED,
    MARVEL_GARBAGE_PROCESSED_ATTACK_AUDIO,
    MARVEL_GARBAGE_SPAWN_DEATH_BIN_FX, MARVEL_GARBAGE_DESPAWN,
    MARVEL_GARBAGE_DEATH_AUDIO, MARVEL_GARBAGE_DEATH_NOTICE_46
} MarvelGarbageEffectKind;
typedef struct MarvelGarbageEffect {
    MarvelGarbageEffectKind kind;
    float dt;
    bool enabled;
} MarvelGarbageEffect;
typedef struct MarvelGarbageEnvironment {
    void *prop;
    bool (*observe)(void *, bool *frozen, bool *authority);
    bool (*apply)(void *, MarvelGarbageEffect);
} MarvelGarbageEnvironment;

void marvel_garbage_init(MarvelGarbageProp *);
bool marvel_garbage_can_be_hurt(bool ordinary_character_flag, bool visible_on_screen);
/* Plain local AttackResult. Store the real result/instigator in adapter before
 * invoking; kind values 0 Hit and 2 Knockdown drive this prop. The passed dead
 * flag is the DAMAGE TAKER result, not heuristic lethality from an overlap. */
bool marvel_garbage_local_attack_result(MarvelGarbageProp *, const MarvelGarbageEnvironment *,
                                        int result_kind, bool damage_taker_dead);
bool marvel_garbage_tick(MarvelGarbageProp *, const MarvelGarbageEnvironment *, float dt);

#endif
