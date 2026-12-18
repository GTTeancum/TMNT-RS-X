#ifndef MARVEL_RUSHER_RIDER_SPAWN_H
#define MARVEL_RUSHER_RIDER_SPAWN_H

#include <stdbool.h>
#include <stdint.h>

typedef struct MarvelRiderPoint { float x,y,z; } MarvelRiderPoint;
typedef struct MarvelRiderGuid { uint8_t identity[16]; } MarvelRiderGuid;
typedef struct MarvelRiderActor MarvelRiderActor; /* opaque live GameObject identity */

typedef enum MarvelRiderSpawnResult {
    MARVEL_RIDER_UNSUPPORTED, MARVEL_RIDER_NO_REQUEST,
    MARVEL_RIDER_ATTEMPT_NO_ACTOR, MARVEL_RIDER_SPAWNED
} MarvelRiderSpawnResult;

/* Owner must bind these to the exact managed-equivalent local, concrete
 * EnemyRusher path. The adapter neither owns nor selects pool slots. All
 * data and actor identities borrow the actual synchronous spawn call only. */
typedef struct MarvelRiderSpawnOps {
    void *ctx;
    bool (*local_rusher)(void *,MarvelRiderActor *);
    const char *(*path)(void *,MarvelRiderActor *);
    bool (*keys)(void *,MarvelRiderActor *,int32_t *count,int32_t *cursor);
    bool (*key_at)(void *,MarvelRiderActor *,int32_t,MarvelRiderGuid *);
    void (*set_cursor)(void *,MarvelRiderActor *,int32_t);
    MarvelRiderPoint (*position)(void *,MarvelRiderActor *);
    MarvelRiderPoint (*spawn_offset)(void *,MarvelRiderActor *); /* unmirrored */
    bool (*flipped)(void *,MarvelRiderActor *);
    /* The original preferred-ID overload (sendToNetwork=false,
     * reliable=false, global=true, indexAuthority=-1), not first free.
     * False denotes missing provider; true + NULL is a real null return.
     * True + actor requires the original post-spawn Enemy checked cast,
     * not a legacy OBJ_ENEMY kind alias. */
    bool (*spawn_enemy)(void *,const char *,MarvelRiderPoint,
                        MarvelRiderGuid,MarvelRiderActor **);
    /* Must complete actual SetupRider incl. RepositionOutsideWalls(NULL,
     * false) on the same returned actor. No assumed gravity or fake anchor. */
    void (*setup_rider)(void *,MarvelRiderActor *,MarvelRiderActor *,bool);
    bool (*authority)(void *,MarvelRiderActor *);
    MarvelRiderGuid (*live_id)(void *,MarvelRiderActor *);
    int32_t (*horizontal_value)(void *,MarvelRiderActor *);
    /* Targeted to the parent, original synchronous local dispatch of #58,
     * post-setup child identity and position, direction UnitX*parent facing,
     * flag=false, sendOverNetwork=true, reliable=true. No remote support here. */
    void (*dispatch_rider_spawned)(void *,MarvelRiderActor *,MarvelRiderGuid,
                                  MarvelRiderPoint,MarvelRiderPoint);
    /* Resolves the real active Scene's BeatEmUp camera and optional block
     * after dispatch; naturally a no-op if no such camera/block. */
    void (*add_to_current_wave)(void *,MarvelRiderActor *);
    void (*clear_parent_delay)(void *,MarvelRiderActor *);
    void (*clear_parent_camera_collision)(void *,MarvelRiderActor *);
} MarvelRiderSpawnOps;

/* Shared *local entry* of animation custom message type 4 (after Enemy base
 * callback) and offline StateSliding Start (after PlayAnimation(KO)).
 * Neither emits sliding-specific #76 nor transitions the parent FSM.
 * Do not route replicated #58 or other animation messages through this. */
MarvelRiderSpawnResult marvel_rusher_rider_spawn_from_owner_anchor(
    const MarvelRiderSpawnOps *,MarvelRiderActor *);

#endif
