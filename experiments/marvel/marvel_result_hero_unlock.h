#ifndef MARVEL_RESULT_HERO_UNLOCK_H
#define MARVEL_RESULT_HERO_UNLOCK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    MARVEL_RESULT_HERO_UNLOCK_UNCHANGED,
    MARVEL_RESULT_HERO_UNLOCK_CHANGED,
    MARVEL_RESULT_HERO_UNLOCK_UNAVAILABLE,
    MARVEL_RESULT_HERO_UNLOCK_INCOMPLETE /* a write was attempted; do not replay */
} MarvelResultHeroUnlockStatus;

typedef struct {
    /* Actual GameInfo.CurrentStageData.ID from this result listener. A null
     * value with true means no CurrentStageData, not a provider failure. */
    bool (*get_current_stage_id)(void *, const char **);
    bool (*catalog_count)(void *, size_t *);
    /* Both indices must refer to the existing same catalog generation. */
    bool (*profile_hero_count)(void *, uint64_t profile, size_t *);
    bool (*read_lockstate)(void *, uint64_t profile, size_t hero, int32_t *);
    bool (*catalog_unlock_condition)(void *, size_t hero, const char **);
    bool (*set_lockstate)(void *, uint64_t profile, size_t hero, int32_t);
} MarvelResultHeroUnlockOps;

/* Only at MainHUD's result listener after storing real LevelCompletionInfo
 * and obtaining the real unique typed SaveGame list. Profile identities
 * must be unique object identities in first registered occurrence order,
 * not one entry per body, seat, account label or chosen hero slot.
 * Stage progress, save request, popup and final result dispatch are not here. */
MarvelResultHeroUnlockStatus marvel_result_hero_unlock(
    const MarvelResultHeroUnlockOps *, void *owner, bool mission_clear,
    const uint64_t *unique_profiles, size_t profile_count);

#endif
