#ifndef MARVEL_ARCADE_END_STAGE_H
#define MARVEL_ARCADE_END_STAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    MARVEL_ARCADE_END_CHARACTER_SELECT,
    MARVEL_ARCADE_END_MISSION_SELECT, /* Actual Arcade vote context. */
    MARVEL_ARCADE_END_CUTSCENE,
    MARVEL_ARCADE_END_CREDITS
} MarvelArcadeEndContext;

typedef enum {
    MARVEL_ARCADE_END_UNAVAILABLE, /* Do not retry: earlier effects may have occurred. */
    MARVEL_ARCADE_END_WRONG_MODE,
    MARVEL_ARCADE_END_CONTEXT_REQUESTED,
    MARVEL_ARCADE_END_STAGE_REQUESTED,
    MARVEL_ARCADE_END_NULL_STAGE_NOOP
} MarvelArcadeEndResult;

typedef struct {
    void *owner;
    bool (*is_arcade)(void *, bool *);
    bool (*has_current_stage)(void *, bool *);
    bool (*next_typed_stage_ids)(void *, uint64_t *list); /* zero is actual null */
    bool (*next_id_count)(void *, uint64_t list, size_t *count);
    /* First actual StageID.GetStage; success + zero is real resolved null. */
    bool (*resolve_first_stage_id)(void *, uint64_t list, uint64_t *stage);
    bool (*switch_stage)(void *, uint64_t stage, bool play_intro, bool reset_arcade);
    bool (*current_is_last_level)(void *, bool *);
    bool (*set_credits_in_game)(void *, bool);
    /* Zero for actual managed null/empty, not failed lookup. */
    bool (*current_general_ending)(void *, uint64_t *ending);
    bool (*set_only_cutscene_to_load)(void *, uint64_t ending);
    bool (*set_cutscene_next_context)(void *, MarvelArcadeEndContext);
    bool (*update_story_progression_achievements)(void *);
    bool (*update_stage_challenge_achievements)(void *);
    bool (*switch_context_black)(void *, MarvelArcadeEndContext, float seconds,
                                 bool add, bool fade_out_music);
} MarvelArcadeEndStageOps;

/* At an already admitted Arcade OnEndStage delivery only. Caller owns the
 * post-credit wait, host/message/latch, result and actual stage lifecycle. */
MarvelArcadeEndResult marvel_arcade_end_stage(const MarvelArcadeEndStageOps *);

#endif
