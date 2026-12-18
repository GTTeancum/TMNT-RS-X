#ifndef MARVEL_MISSION_AWARD_H
#define MARVEL_MISSION_AWARD_H

#include "marvel_mission_result_rows.h"

typedef enum MarvelMissionAwardStat {
    MARVEL_AWARD_ENEMIES_DEFEATED,
    MARVEL_AWARD_DODGES,
    MARVEL_AWARD_JUMPS,
    MARVEL_AWARD_BLOCKS,
    MARVEL_AWARD_PARRIES,
    MARVEL_AWARD_DAMAGE_TAKEN,
    MARVEL_AWARD_PICKUPS,
    MARVEL_AWARD_SWAPS,
    MARVEL_AWARD_POWER_ATTACKS
} MarvelMissionAwardStat;

typedef struct MarvelMissionAwardOps {
    void *ctx;
    /* Same actual registry as result rows, including GamePlayerInfo which
     * are NOT eligible for a snapshot row. NULL = genuine other type only. */
    bool (*registered_count)(void *,size_t *);
    bool (*registered_at)(void *,size_t,const MarvelResultRegisteredPlayer **);
    bool (*score)(void *,const MarvelResultRegisteredPlayer *,int32_t *);
    bool (*player_id)(void *,const MarvelResultRegisteredPlayer *,uint8_t *);
    /* Verify existing provider bindings only, without reading stats or RNG:
     * every metric for the subject and actual different-PlayerID peers.
     * True may be vacuous if there are no such peers; report their presence
     * so missing stat operations can be rejected before drawing. */
    bool (*comparison_bindings_ready)(void *,const MarvelResultRegisteredPlayer *,bool *has_different_id_peer);
    bool (*stat)(void *,const MarvelResultRegisteredPlayer *,MarvelMissionAwardStat,int32_t *);
    bool (*time_sprinting)(void *,const MarvelResultRegisteredPlayer *,float *);
    /* Caller's real current ParisMath-compatible cursor, no seeding or RNG
     * override. Source integer GetRandom(min,max) is inclusive at both ends. */
    bool (*draw_inclusive)(void *,int32_t min,int32_t max,int32_t *);
} MarvelMissionAwardOps;

typedef enum MarvelMissionAwardStatus {
    MARVEL_MISSION_AWARD_OK,MARVEL_MISSION_AWARD_NOT_SELECTED,
    MARVEL_MISSION_AWARD_UNSUPPORTED_ROUTE,MARVEL_MISSION_AWARD_INVALID,
    MARVEL_MISSION_AWARD_PROVIDER_UNAVAILABLE,MARVEL_MISSION_AWARD_RNG_ERROR
} MarvelMissionAwardStatus;

/* Genuine disconnected per-row leaf after that row's XP, before appending
 * the row. Requires same pinned actual roster and already eligible subject.
 * Failures that occur after the draw are NOT safely retryable. */
MarvelMissionAwardStatus marvel_select_mission_award(MarvelMissionResultRoute,
    const MarvelResultRegisteredPlayer *,const MarvelMissionAwardOps *,uint8_t *award_code);

#endif
