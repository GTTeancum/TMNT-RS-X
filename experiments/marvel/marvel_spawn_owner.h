#ifndef MARVEL_SPAWN_OWNER_H
#define MARVEL_SPAWN_OWNER_H

#include "marvel_scene_participants.h"

typedef struct {
    float x, y, z;
} MarvelSpawnPoint;

typedef struct {
    MarvelSceneIdentity participant;
    int32_t player_id;
    MarvelSpawnPoint position;
    bool at_spawn_point; /* passed through to Player.SpawnIn; not the force flag */
    bool forced;
} MarvelSpawnRequest;

typedef struct {
    void *ctx;
    /* Read actual GamePlayerInfo.GetActorTemplate(physical fixed index).
       The token identifies a real cooked template; it never owns content. */
    bool (*read_template)(void *, MarvelSceneIdentity, unsigned, MarvelSceneIdentity *);
    /* Native pool/materializer performs actual object admission (not the
       Scene.players append), native reset and load/JustSpawned services. */
    bool (*spawn_and_adopt)(void *, MarvelSceneIdentity, MarvelSpawnPoint, MarvelSceneIdentity *);
    bool (*write_fixed_index)(void *, MarvelSceneIdentity, unsigned);
    bool (*virtual_spawn_in)(void *, MarvelSceneIdentity, const MarvelSpawnRequest *);
    bool (*post_spawn_body_reset_if_present)(void *, MarvelSceneIdentity);
    bool (*read_current_hero_index)(void *, MarvelSceneIdentity, unsigned *);
    bool (*set_raw_active)(void *, MarvelSceneIdentity, bool);
} MarvelSpawnOps;

typedef enum {
    MARVEL_SPAWN_COMPLETE,
    MARVEL_SPAWN_NOT_ADMITTED,
    MARVEL_SPAWN_INCOMPLETE
} MarvelSpawnStatus;

/* GameInfo.SpawnPlayer inner owner, after actual Scene2d eligibility, slot-0
   template presence, and spawn position. Outer owner broadcasts PlayerInfo
   #17-equivalent only on COMPLETE. INCOMPLETE may contain adopted actors and
   already-fired callbacks: retain actual identities; don't retry/roll back. */
MarvelSpawnStatus marvel_spawn_participant(MarvelSceneParticipants *registry,
                                          const MarvelSpawnRequest *request, const MarvelSpawnOps *ops);

#endif
