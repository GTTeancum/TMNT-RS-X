#ifndef MARVEL_MISSION_RESULT_ROWS_H
#define MARVEL_MISSION_RESULT_ROWS_H

#include "marvel_mission_result_publish.h"
#include <stddef.h>
#include <stdint.h>

typedef struct MarvelResultRegisteredPlayer MarvelResultRegisteredPlayer;

typedef struct MarvelResultEligibleFields {
    uint8_t player_id; /* registered PlayerInfo.PlayerID, not the input port */
    int32_t main_hero_id,main_palette_id,secondary_hero_id,secondary_palette_id;
    int32_t best_combo,score;
} MarvelResultEligibleFields;

typedef struct MarvelResultEligibleRow {
    MarvelResultEligibleFields player;
    /* Only real record absence permits the source default zero. Keep explicit
     * presence for the owner; the current helper has no award value at all. */
    bool has_main_xp,has_secondary_xp;
    int32_t main_start_xp,secondary_start_xp;
} MarvelResultEligibleRow;

typedef struct MarvelResultRowSummary {
    size_t eligible_rows;
    uint8_t award_winner_player_id; /* source accumulator default 0 */
    bool has_scored_winner; /* diagnostic, not an additional source result field */
} MarvelResultRowSummary;

typedef struct MarvelResultRosterOps {
    void *ctx;
    /* Read actual owner roster at the same synchronous snapshot edge; pinned
     * order/lifetime during this pass. No Scene.players or copied roster.
     * registered_at succeeds with NULL only for an actual non-GamePlayerInfo
     * row. Unavailable observations fail, never silently become NULL. */
    bool (*registered_count)(void *,size_t *);
    bool (*registered_at)(void *,size_t,const MarvelResultRegisteredPlayer **);
    bool (*hero_slot_count)(void *,const MarvelResultRegisteredPlayer *,size_t *);
    bool (*hero_slot_used)(void *,const MarvelResultRegisteredPlayer *,size_t,bool *);
    /* Actual PlayerID, slots [0,1], roster maximum combo and true score.
     * Called only for exactly two used slots; no field may use a guessed
     * default, active-hero lookup or stock completion counter. */
    bool (*eligible_fields)(void *,const MarvelResultRegisteredPlayer *,MarvelResultEligibleFields *);
    bool (*hero_total_xp)(void *,const MarvelResultRegisteredPlayer *,size_t,bool *has_record,int32_t *);
    /* Actually owned staging storage only, in original order. Callback may
     * copy the transient row; no XP, save, award or outcome dispatch here. */
    bool (*stage_row)(void *,size_t roster_ordinal,size_t result_ordinal,
        const MarvelResultRegisteredPlayer *,const MarvelResultEligibleRow *);
} MarvelResultRosterOps;

typedef enum MarvelResultRowStatus {
    MARVEL_RESULT_ROWS_OK,MARVEL_RESULT_ROWS_NOT_SELECTED,MARVEL_RESULT_ROWS_UNSUPPORTED_ROUTE,
    MARVEL_RESULT_ROWS_INVALID,MARVEL_RESULT_ROWS_OWNER_ERROR,MARVEL_RESULT_ROWS_STAGING_ERROR
} MarvelResultRowStatus;

/* Only membership, authentic input projection and winner-id selection. On
 * failure discard row staging; no partial result is publishable. This is not
 * the final result builder and does not compute any per-row LevelAward. */
MarvelResultRowStatus marvel_stage_eligible_mission_rows(MarvelMissionResultRoute,
    const MarvelResultRosterOps *,MarvelResultRowSummary *);

#endif
