#ifndef MARVEL_SPAWN_IN_POLICY_H
#define MARVEL_SPAWN_IN_POLICY_H

#include "marvel_scene_participants.h"

typedef enum {
    MARVEL_SPAWN_IN_WAIT_FOR_PLAYER_INFO, /* managed 0 */
    MARVEL_SPAWN_IN_EXISTING_CUTSCENE,   /* managed 1 */
    MARVEL_SPAWN_IN_IDLE                 /* managed 5; not Fall */
} MarvelSpawnInEntry;

typedef struct {
    void *ctx;
    /* Must query cooked playfield at the actual body's physical X,Y. */
    bool (*sample_height_at_live_xy)(void *, MarvelSceneIdentity actor, float *height);
    bool (*read_live_z)(void *, MarvelSceneIdentity actor, float *z);
    bool (*write_spawn_dropping_in)(void *, MarvelSceneIdentity actor, bool dropping);
    /* Actual virtual SetPlayerInfo; includes fixed HeroInfo, setup and Activate. */
    bool (*set_player_info)(void *, MarvelSceneIdentity actor, MarvelSceneIdentity participant);
    bool (*read_cached_character_info)(void *, MarvelSceneIdentity actor, MarvelSceneIdentity *character_info);
    bool (*read_spawn_dropping_in)(void *, MarvelSceneIdentity actor, bool *dropping);
    bool (*read_selected_hero_info)(void *, MarvelSceneIdentity participant, MarvelSceneIdentity *hero_info);
    bool (*read_actor_fixed_hero_info)(void *, MarvelSceneIdentity actor, MarvelSceneIdentity *hero_info);
    /* Actual authored CharacterInfo.SpawnSound at normal channel (-1 in source). */
    bool (*play_authored_spawn_sound)(void *, MarvelSceneIdentity character_info);
    bool (*read_editor_mode)(void *, bool *);
    bool (*read_has_player_info)(void *, MarvelSceneIdentity actor, bool *);
    bool (*read_has_cached_cutscene)(void *, MarvelSceneIdentity actor, bool *);
    bool (*enter_existing_player_state)(void *, MarvelSceneIdentity actor, MarvelSpawnInEntry);
} MarvelSpawnInOps;

/* Callable only for a live adopted body with its real fixed slot published;
   requires a nonzero typed participant handle. False may follow real side effects
   and means incomplete native binding, not a gameplay veto or a safe retry. */
bool marvel_apply_player_spawn_in(MarvelSceneIdentity actor, MarvelSceneIdentity participant,
                                  bool spawn_at_start, bool forced, const MarvelSpawnInOps *ops);

#endif
