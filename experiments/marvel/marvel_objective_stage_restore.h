#ifndef MARVEL_OBJECTIVE_STAGE_RESTORE_H
#define MARVEL_OBJECTIVE_STAGE_RESTORE_H

#include "marvel_objective_stage_bind.h"

typedef struct MarvelObjectiveStageRestoreOps {
    void *ctx;
    /* Existing owner resets the actual slot (Count/remaining, completed,
     * failed), then its existing typed identity ledger. Count is effective
     * for this Reset, not a write to the immutable authored row. */
    bool (*reset_owned_slot)(void *,Challenges *,Challenge *,const MarvelExtObjective *,int32_t effective_count);
    /* NULL handle = no typed local-host SaveGame. The owner retains lifetime. */
    bool (*local_host_save)(void *,void **profile);
    /* Existing profile GetOrCreateStageCompletionInfo then Contains(GUID).
     * Call once per authored row, even when multiple rows share the record. */
    bool (*saved_objective)(void *,void *profile,MarvelExtBytes stage_key,MarvelExtId objective,bool *present);
    /* Existing silent saved-state path (completed=true, remaining=0).
     * Not RemainingCount setter, ordinary Completed effects, HUD or score. */
    bool (*restore_owned_slot)(void *,Challenges *,Challenge *,const MarvelExtObjective *);
    /* Existing profile cube operation implements empty/unresolved/already
     * owned no-op. No file save or new completion entry on this edge. */
    bool (*restore_cube)(void *,void *profile,MarvelExtBytes typed_cube);
} MarvelObjectiveStageRestoreOps;

typedef enum MarvelObjectiveStageRestoreStatus {
    MARVEL_OBJECTIVE_RESTORE_OK, MARVEL_OBJECTIVE_RESTORE_NOT_SELECTED,
    MARVEL_OBJECTIVE_RESTORE_INVALID_BINDING, MARVEL_OBJECTIVE_RESTORE_OWNER_ERROR
} MarvelObjectiveStageRestoreStatus;

typedef enum MarvelObjectiveStageRestorePhase {
    MARVEL_OBJECTIVE_RESTORE_PREFLIGHT, MARVEL_OBJECTIVE_RESTORE_RESET_SLOT,
    MARVEL_OBJECTIVE_RESTORE_HOST_SAVE, MARVEL_OBJECTIVE_RESTORE_FIND_SAVED,
    MARVEL_OBJECTIVE_RESTORE_SILENT_COMPLETE, MARVEL_OBJECTIVE_RESTORE_REWARD,
    MARVEL_OBJECTIVE_RESTORE_FINISHED
} MarvelObjectiveStageRestorePhase;

typedef struct MarvelObjectiveStageRestoreIssue {
    MarvelObjectiveStageRestorePhase phase;
    size_t slot; /* SIZE_MAX when no row is implicated */
} MarvelObjectiveStageRestoreIssue;

/* Only the already selected Story stage's OnBeforeResetStage owner edge.
 * No general Stage Init or new fallback stage selection. On owner error,
 * some callbacks may already have succeeded; do not retry blindly. */
MarvelObjectiveStageRestoreStatus marvel_reset_restore_bound_objectives(bool selected_marvel_story,
    const MarvelObjectiveStageBinding *,const MarvelExtObjectiveStage *current_stage,Challenges *,
    const MarvelObjectiveStageRestoreOps *,MarvelObjectiveStageRestoreIssue *);

#endif
