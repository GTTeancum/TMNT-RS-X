#ifndef MARVEL_NATIVE_SPAWN_OPS_H
#define MARVEL_NATIVE_SPAWN_OPS_H

#include "marvel_extension_records.h"
#include <stddef.h>
#include "enemy.h"

typedef enum MarvelNativeSpawnStatus {
    MARVEL_NATIVE_SPAWN_OK,
    MARVEL_NATIVE_SPAWN_MARKER,
    MARVEL_NATIVE_SPAWN_UNSUPPORTED,
    MARVEL_NATIVE_SPAWN_BAD_INPUT,
    MARVEL_NATIVE_SPAWN_OWNER_ERROR
} MarvelNativeSpawnStatus;

/* Immutable borrowed action data. No timer, program counter, actor state
 * machine, animation clock, or separate position/body owner. */
typedef struct MarvelSpawnTextView { const uint8_t *data; size_t size; } MarvelSpawnTextView;

typedef struct MarvelNativeSpawnOp {
    MarvelExtSpawnAction decoded;
    MarvelSpawnTextView text; /* borrowed resolved clip view within admitted native pool */
    bool may_wait;
} MarvelNativeSpawnOp;

typedef struct MarvelNativeSpawnRun {
    MarvelSpawnTextView animation_override;
    float gravity_acceleration,gravity_cap,offscreen_distance,distance;
} MarvelNativeSpawnRun;

typedef struct MarvelNativeSpawnOps {
    void *ctx;
    /* Source-only local authoritative adapter. Check real selection and
     * authority; no fallback for unknown product, editor or remote mode. */
    bool (*owns_local_enemy)(void *,Enemy *,Scene *,bool *);
    bool (*native_clip_name)(void *,Enemy *,MarvelSpawnTextView,const char **);
    bool (*logical_height)(void *,Scene *,float *);
    bool (*publish_position)(void *,Enemy *,Scene *,Vec3);
    bool (*set_fall_target_z)(void *,Enemy *,Scene *,float);
    bool (*enter_fall)(void *,Enemy *,Scene *);
    /* Names use runtime argument order, not the different wire ordering. */
    bool (*enter_jump)(void *,Enemy *,Scene *,float vertical,float horizontal,float speed);
    bool (*enter_ground_run)(void *,Enemy *,Scene *,const MarvelNativeSpawnRun *);
    /* Must go through the real typed attack state's synchronous transition;
     * it can stop the same current action before this callback returns. */
    bool (*start_configured_attack)(void *,Enemy *,Scene *);
    bool (*ignore_replicated_position)(void *,Enemy *,Scene *,bool);
    bool (*observe_jump_fall_done)(void *,Enemy *,Scene *,bool *);
    bool (*observe_body_vz)(void *,Enemy *,Scene *,float *);
    bool (*observe_run_done)(void *,Enemy *,Scene *,bool *);
    bool (*clear_run_seek)(void *,Enemy *,Scene *);
} MarvelNativeSpawnOps;

/* Translate a single already-decoded record, retaining caller's source
 * order and ordinal. This is not a whole-file runtime validator. */
MarvelNativeSpawnStatus marvel_native_spawn_translate(const MarvelExtSpawnAction *,MarvelSpawnTextView text_pool,MarvelNativeSpawnOp *);
MarvelNativeSpawnStatus marvel_native_spawn_start(const MarvelNativeSpawnOp *,const MarvelNativeSpawnOps *,Enemy *,Scene *);
MarvelNativeSpawnStatus marvel_native_spawn_done(const MarvelNativeSpawnOp *,const MarvelNativeSpawnOps *,Enemy *,Scene *,
                                                 float owner_action_elapsed,bool *);
MarvelNativeSpawnStatus marvel_native_spawn_stop(const MarvelNativeSpawnOp *,const MarvelNativeSpawnOps *,Enemy *,Scene *);

#endif
