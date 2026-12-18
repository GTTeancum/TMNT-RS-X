#ifndef MARVEL_NEXT_RUN_SPAWN_H
#define MARVEL_NEXT_RUN_SPAWN_H

#include <stdbool.h>
#include <stdint.h>

/* Authored ordinary grounded CamBlock_01 Run_80_NoWait, Run_100_NoWait and
 * Run_140_Attack only. The scene owns the real actor, outer FSM and collision
 * layers, animations, attack tables, wave leases, and both object positions.
 * No function launches physics, claims an actor lease or simulates a hit. */

typedef struct MarvelRunVec3 { float x, y, z; } MarvelRunVec3;

typedef enum MarvelRunRoute {
    MARVEL_RUN_80_NO_WAIT = 80, MARVEL_RUN_100_NO_WAIT = 100,
    MARVEL_RUN_140_ATTACK = 140
} MarvelRunRoute;

typedef enum MarvelRunFrame {
    MARVEL_RUN_FRAME_UNAVAILABLE,  /* adapter lacks the current source rect */
    MARVEL_RUN_FRAME_VALID,        /* transformed relative current frame */
    MARVEL_RUN_FRAME_SOURCE_INVALID /* stock animator returns (0,0,20,20) */
} MarvelRunFrame;

typedef struct MarvelRunActorView {
    MarvelRunVec3 position, speed, max_speed;
    bool authority, active, dead, entered_combat, outer_changed;
    bool facing_right, displacement_enabled, passive_speed_allowed;
    bool visible_on_screen, keep_on_screen, can_collide_camera;
    uint32_t collision_mask;
    int32_t collision_rect_x, collision_rect_width;
    bool camera_resolved;
    int32_t screen_left, screen_right; /* real GameCamera2d.GetScreenZone */
    float camera_x, camera_width;    /* raw camera, for body visibility test */
    MarvelRunFrame frame;
    int32_t frame_left, frame_right;
    float movement_speed_factor;
} MarvelRunActorView;

typedef struct MarvelRunSpawnConfig {
    MarvelRunRoute route;
    float run_speed, run_acceleration, gravity_acceleration, gravity_max_speed;
} MarvelRunSpawnConfig;

typedef enum MarvelRunEffectKind {
    MARVEL_RUN_DISABLE_PLAYFIELD,
    MARVEL_RUN_RECOMPUTE_VISIBILITY,
    MARVEL_RUN_SET_POSITION,
    MARVEL_RUN_START_RUNNING, /* for these actors normally selects Walk */
    MARVEL_RUN_UPDATE_RUNNING,
    MARVEL_RUN_ENABLE_BODY,
    MARVEL_RUN_RESET_DISPLACEMENT, /* speed=0; max=(0,0,value.z), accel=(0,0,value.x) */
    MARVEL_RUN_BOUNDARY_X,
    MARVEL_RUN_PASSIVE_SPEED,
    MARVEL_RUN_CLEAR_TARGET,
    MARVEL_RUN_SET_SEEK, /* renderer-independent world XY; reset old direction overrides */
    MARVEL_RUN_CLEAR_SEEK,
    MARVEL_RUN_MOVE, /* value.x/y target; value.z accel for X and Y; leave Z untouched */
    MARVEL_RUN_SET_FACING,
    MARVEL_RUN_START_NESTED_IDLE,
    MARVEL_RUN_START_FIXED_ATTACK, /* fixed actor attack, at current XYZ, no chooser */
    MARVEL_RUN_IGNORE_REPLICATED_POSITION,
    MARVEL_RUN_UPDATE_SPAWN_FLOOR, /* force if enabled=true; actual floor callback below */
    MARVEL_RUN_ENABLE_PLAYFIELD,
    MARVEL_RUN_REQUEST_IDLE,    /* real ChangeState(7), synchronously call outer_exit */
    MARVEL_RUN_INITIAL_COOLDOWN,
    MARVEL_RUN_ENABLE_CAMERA_COLLISION,
    MARVEL_RUN_COMBAT_TRIGGER,     /* DoTriggerHandleEvent(4), not an attack or wave admission */
    MARVEL_RUN_MARK_ENTERED_COMBAT
} MarvelRunEffectKind;

typedef struct MarvelRunEffect {
    MarvelRunEffectKind kind;
    MarvelRunVec3 value;
    bool enabled;
} MarvelRunEffect;

/* Observe actual state and implement effects synchronously. START_FIXED_ATTACK
 * is the real Enemy.StartSpawnSequenceAttack contract, including the attack
 * flag, fixed settings/cooldown and outer FSM change. If the transition leaves
 * Spawning, the outer Exit callback must call marvel_run_spawn_outer_exit
 * before returning from apply, as the source FSM does. Failure is fail-stop,
 * not transactional rollback of preceding engine effects. */
typedef struct MarvelRunEnvironment {
    void *actor;
    bool (*observe)(void *actor, MarvelRunActorView *out);
    bool (*apply)(void *actor, MarvelRunEffect effect);
} MarvelRunEnvironment;

typedef enum MarvelRunStage {
    MARVEL_RUN_FRESH, MARVEL_RUN_WAIT_TRIGGER, MARVEL_RUN_TRAVERSING,
    MARVEL_RUN_NESTED_IDLE, MARVEL_RUN_ATTACK_ON_STACK, MARVEL_RUN_EXHAUSTED
} MarvelRunStage;

typedef struct MarvelRunSpawn {
    MarvelRunSpawnConfig config;
    MarvelRunStage stage;
    float seek_x, seek_y, last_dist_sq;
    bool seek_present, playfield_disabled, outer_exit_seen, fault;
} MarvelRunSpawn;

bool marvel_run_spawn_init(MarvelRunSpawn *, MarvelRunSpawnConfig);
/* StateSpawnWaitingCamBlock itself disables the body before prepare. */
bool marvel_run_spawn_prepare(MarvelRunSpawn *, const MarvelRunEnvironment *);
/* Call after #36 guards accept, before changing the actual outer FSM.
 * This performs SpawnSequencePlayer.Reset: Stop first, then reset index/phase.
 * The matched CameraBlock sender and active lease belong to the scene. */
bool marvel_run_spawn_reset_for_message36(MarvelRunSpawn *, const MarvelRunEnvironment *);
/* Call from the real, accepted #36 transition's outer Spawning.Enter. Do not
 * use wave membership or active visibility as a substitute for message delivery. */
bool marvel_run_spawn_start_post(MarvelRunSpawn *, const MarvelRunEnvironment *);
/* Actor2d FSM interaction, then Enemy.Tick's nested FSM, then external body
 * physics and post-tick. Do NOT run outer_tick again to shortcut an arrival. */
bool marvel_run_spawn_outer_tick(MarvelRunSpawn *, const MarvelRunEnvironment *);
bool marvel_run_spawn_nested_tick(MarvelRunSpawn *, const MarvelRunEnvironment *);
bool marvel_run_spawn_post_tick(MarvelRunSpawn *, const MarvelRunEnvironment *);
bool marvel_run_spawn_outer_exit(MarvelRunSpawn *, const MarvelRunEnvironment *);

/* Independent of lease/visibility ownership. Useful on later real TryActivate
 * calls as well as EnterCombat. Camera bit=1024, playfield bit=1. */
bool marvel_run_camera_collision_ready(const MarvelRunActorView *);

/* Owned source UpdateCollisions height policy. Caller obtains height from real
 * playfield GetHeightAtPos when allowed (32767 is source no-height sentinel;
 * a missing/unmapped sidecar is NOT a source sentinel). This returns writes
 * only, never updates velocity or asserts a grounded contact. */
typedef struct MarvelRunFloorChange {
    bool write_collision_z, write_body_z;
    float collision_z, body_z;
} MarvelRunFloorChange;
bool marvel_run_spawn_floor_change(int32_t verified_height,
    float actor_z, float body_z, MarvelRunFloorChange *out);

#endif
