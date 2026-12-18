#ifndef MARVEL_RESULT_XP_H
#define MARVEL_RESULT_XP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint64_t MarvelResultIdentity; /* opaque registry identity; 0 is absent */
typedef struct MarvelXpResultRow {
    int32_t player_id,best_combo,score;
} MarvelXpResultRow;

typedef struct MarvelResultXpOps {
    void *ctx;
    bool (*resolve_registered_player)(void *,int32_t player_id,MarvelResultIdentity *);
    /* Native GetHeroSaveInfo(i): missing save or unused/out-of-count slot
     * returns no key. Resolve live slot's CharacterIndex into that player's
     * HeroInfo by stable save key. Never consult Active/CurrentHeroIndex,
     * avatar object, or the result's presentation hero IDs. */
    bool (*resolve_saved_hero)(void *,MarvelResultIdentity player,unsigned slot,MarvelResultIdentity *);
    bool (*read_total_xp)(void *,MarvelResultIdentity saved_hero,int32_t *);
    /* The real HeroInfo TotalXP setter owns cap/validation (hero rank, not
     * team rank), and writes existing Marvel progression storage. */
    bool (*set_total_xp)(void *,MarvelResultIdentity saved_hero,int32_t);
    bool (*resolve_save)(void *,MarvelResultIdentity player,MarvelResultIdentity *);
    bool (*update_hero_maxed_achievement)(void *,MarvelResultIdentity save);
    bool (*update_team_level_achievement)(void *,MarvelResultIdentity save);
} MarvelResultXpOps;

/* One actual committed Marvel level result (#82). Origin owns delivery;
 * no MissionClear, time, mode, local-seat or actor filter is applied here.
 * No disk write, HUD/camera effects, rank threshold math or stage completion. */
bool marvel_result_apply_xp(const MarvelResultXpOps *,const MarvelXpResultRow *rows,size_t count);

#endif
