#ifndef MARVEL_MISSION_AWARDED_ROWS_H
#define MARVEL_MISSION_AWARDED_ROWS_H

#include "marvel_mission_award.h"

typedef struct MarvelMissionAwardedRow {
    MarvelResultEligibleRow result;
    uint8_t level_award;
} MarvelMissionAwardedRow;

typedef struct MarvelMissionAwardedRowOps {
    const MarvelResultRosterOps *rows;
    const MarvelMissionAwardOps *awards;
    void *append_ctx;
    /* Existing snapshot owner's provisional append, not result publication.
     * The input row is a borrowed call-lifetime value. */
    bool (*append)(void *,size_t roster_ordinal,size_t result_ordinal,
        const MarvelResultRegisteredPlayer *,const MarvelMissionAwardedRow *);
} MarvelMissionAwardedRowOps;

typedef enum MarvelMissionAwardedRowsStatus {
    MARVEL_AWARDED_ROWS_OK, MARVEL_AWARDED_ROWS_NOT_SELECTED,
    MARVEL_AWARDED_ROWS_UNSUPPORTED_ROUTE, MARVEL_AWARDED_ROWS_INVALID_BINDING,
    MARVEL_AWARDED_ROWS_ROSTER_ERROR, MARVEL_AWARDED_ROWS_AWARD_ERROR,
    MARVEL_AWARDED_ROWS_APPEND_ERROR
} MarvelMissionAwardedRowsStatus;

typedef struct MarvelMissionAwardedRowsIssue {
    MarvelResultRowStatus rows_status;
    MarvelMissionAwardStatus award_status;
    size_t roster_ordinal,result_ordinal; /* SIZE_MAX if not observed by the handoff */
    bool award_attempted,append_attempted;
} MarvelMissionAwardedRowsIssue;

/* Opt-in only. Both input ops must use the exact same pinned live
 * registered_count/registered_at callbacks and context. The original
 * partial rows.stage_row is deliberately not called. On any failure discard
 * provisional output; the actual RNG may already have advanced. */
MarvelMissionAwardedRowsStatus marvel_stage_awarded_mission_rows(MarvelMissionResultRoute,
    const MarvelMissionAwardedRowOps *,MarvelResultRowSummary *,MarvelMissionAwardedRowsIssue *);

#endif
