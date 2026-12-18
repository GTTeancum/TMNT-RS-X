#ifndef MARVEL_OBJECTIVE_STAGE_BIND_H
#define MARVEL_OBJECTIVE_STAGE_BIND_H

#include "challenge.h"
#include "marvel_objective_record_view.h"

typedef struct MarvelObjectiveStageBinding {
    const Challenges *owner;
    const MarvelExtObjectiveStage *stage;
    const MarvelExtObjectiveResources *resources;
    const MarvelExtObjective *by_slot[CHALLENGE_MAX];
    size_t count;
} MarvelObjectiveStageBinding;

typedef enum MarvelObjectiveStageBindStatus {
    MARVEL_OBJECTIVE_STAGE_BOUND, MARVEL_OBJECTIVE_STAGE_INVALID,
    MARVEL_OBJECTIVE_STAGE_NOT_SELECTED, MARVEL_OBJECTIVE_STAGE_CAPACITY,
    MARVEL_OBJECTIVE_STAGE_WRONG_STAGE, MARVEL_OBJECTIVE_STAGE_SLOT_MISMATCH,
    MARVEL_OBJECTIVE_STAGE_UNSUPPORTED_KIND
} MarvelObjectiveStageBindStatus;

/* Opt-in registration of an already constructed native Challenge owner.
 * Does not construct LvlChallenge, call challengesStart, pick a difficulty,
 * change dispatch, reset bookkeeping, activate events or write saved state.
 * Caller invalidates the binding before resource release or stage rebuild. */
MarvelObjectiveStageBindStatus marvel_bind_objective_stage(bool selected_marvel_story,
    MarvelExtBytes selected_stage_key,int32_t selected_stage_index,const Challenges *,
    const MarvelExtObjectiveStage *,const MarvelExtObjective *,size_t objective_count,
    const MarvelExtObjectiveResources *,MarvelObjectiveStageBinding *);

/* Use only with the still-current typed stage/owner. Never infer a current
 * stage from a static Challenges object's address; it is reused by TMNT. */
const MarvelExtObjective *marvel_objective_stage_slot(const MarvelObjectiveStageBinding *,
    const MarvelExtObjectiveStage *current_stage,const Challenges *,size_t slot,
    const Challenge *);

#endif
