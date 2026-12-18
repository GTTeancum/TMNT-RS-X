#ifndef MARVEL_LATE_BUG_SPAWN_H
#define MARVEL_LATE_BUG_SPAWN_H

#include <stdbool.h>
#include <stdint.h>

typedef struct MarvelLateVec { float x, y, z; } MarvelLateVec;
typedef enum MarvelLateSpawnKind {
    MARVEL_LATE_DROP_BOUNCE, MARVEL_LATE_HOP
} MarvelLateSpawnKind;
typedef enum MarvelLateClip {
    MARVEL_LATE_CLIP_NONE, MARVEL_LATE_CLIP_UP, MARVEL_LATE_CLIP_APEX,
    MARVEL_LATE_CLIP_DOWN, MARVEL_LATE_CLIP_LAND, MARVEL_LATE_CLIP_IDLE
} MarvelLateClip;
typedef enum MarvelLatePhase {
    MARVEL_LATE_DORMANT, MARVEL_LATE_WAIT_TRIGGER,
    MARVEL_LATE_DROP_FALL, MARVEL_LATE_FIRST_LAND, MARVEL_LATE_BETWEEN,
    MARVEL_LATE_JUMP_FALL, MARVEL_LATE_FINAL_LAND, MARVEL_LATE_ACTION_COMPLETE,
    MARVEL_LATE_FINISHING, MARVEL_LATE_COMBAT
} MarvelLatePhase;

typedef struct MarvelLateSpawnConfig {
    MarvelLateSpawnKind kind;
    float logical_height;
    float vertical_degrees, horizontal_degrees, speed;
    float gravity_z, gravity_max_speed, apex_speed;
    bool has_land_clip;
} MarvelLateSpawnConfig;

typedef struct MarvelLateSpawn {
    MarvelLateSpawnConfig cfg;
    MarvelLatePhase phase;
    float fall_target_z;
    bool waiting_for_collision_update;
    bool initialized;
} MarvelLateSpawn;

typedef struct MarvelLateBody {
    MarvelLateVec position;
    MarvelLateVec velocity;
    bool enabled, grounded; /* Grounded is a real body support witness. */
    MarvelLateClip clip;
    bool clip_finished;
} MarvelLateBody;

enum {
    MARVEL_LATE_PLAYFIELD_OFF = 1u << 0,
    MARVEL_LATE_DROP = 1u << 1,
    MARVEL_LATE_JUMP = 1u << 2,
    MARVEL_LATE_FIRST_TOUCHDOWN = 1u << 3,
    MARVEL_LATE_FIRST_LAND_DONE = 1u << 4,
    MARVEL_LATE_FINAL_TOUCHDOWN = 1u << 5,
    MARVEL_LATE_FINAL_LAND_DONE = 1u << 6,
    MARVEL_LATE_RESCUE = 1u << 7,
    MARVEL_LATE_PLAYFIELD_RESTORE = 1u << 8,
    MARVEL_LATE_ENTER_COMBAT = 1u << 9
};

typedef struct MarvelLateCommand {
    uint32_t events;
    bool write_position, write_motion, play_clip, disable_passive_motion;
    MarvelLateVec position, velocity, acceleration, max_speed;
    MarvelLateClip clip;
} MarvelLateCommand;

typedef struct MarvelLateFloor {
    bool set_collision_z, set_body_z;
    float collision_z, body_z; /* Only Z changes; no X/Y clipping or invented surface. */
} MarvelLateFloor;

bool marvel_late_spawn_init(MarvelLateSpawn *s, const MarvelLateSpawnConfig *cfg);
MarvelLateCommand marvel_late_spawn_prepare(MarvelLateSpawn *s);
/* After validated wave admission. Caller still owns the live motion/body. */
MarvelLateCommand marvel_late_spawn_start(MarvelLateSpawn *s, MarvelLateBody body,
                                           bool current_facing_right);
/* Call BEFORE nested_tick for each normal Enemy.Tick. Apply commands before further samples. */
MarvelLateCommand marvel_late_spawn_outer_tick(MarvelLateSpawn *s, bool current_facing_right);
/* After outer Tick but BEFORE current physics: supply actor's latest observed sample. */
MarvelLateCommand marvel_late_spawn_nested_tick(MarvelLateSpawn *s, MarvelLateBody body);
/* Optional source-backed floor hook AFTER regular physics while playfield bit is off.
 * height_known=false returns no action. Use force only on Stop/restore, with the
 * sequencer's actual sampled Z values (not presentation transform). */
MarvelLateFloor marvel_late_spawn_floor(bool height_known, float measured_height,
                                         float actor_z, float rigid_z, float vz,
                                         bool displacement_enabled, bool force);
/* Optional nested PostTick rescue, AFTER the separate outer/manual floor hook.
 * Authenticated target + strict underflow can enter Land but is marked RESCUE
 * and is not proof of ordinary support. Never substitute guessed/missing geometry. */
MarvelLateCommand marvel_late_spawn_post_tick_rescue(MarvelLateSpawn *s, MarvelLateBody body,
                                                      bool verified_target);
/* On the outer completion tick, AFTER the restore command has been applied.
 * Can be retried later if authority/external state prevents an ordinary exit. */
MarvelLateCommand marvel_late_spawn_enter_combat(MarvelLateSpawn *s, bool active,
                                                   bool authority, bool outer_unchanged,
                                                   bool playfield_restored);

#endif
