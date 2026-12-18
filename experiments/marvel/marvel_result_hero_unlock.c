#include "marvel_result_hero_unlock.h"

#include <string.h>

enum { LOCKSTATE_LOCKED = 0, LOCKSTATE_JUST_UNLOCKED = 2 };

MarvelResultHeroUnlockStatus marvel_result_hero_unlock(
    const MarvelResultHeroUnlockOps *ops, void *owner, bool mission_clear,
    const uint64_t *profiles, size_t count)
{
    if (!mission_clear || !count)
        return MARVEL_RESULT_HERO_UNLOCK_UNCHANGED;
    if (!ops || !profiles || !ops->get_current_stage_id || !ops->catalog_count ||
        !ops->profile_hero_count || !ops->read_lockstate ||
        !ops->catalog_unlock_condition || !ops->set_lockstate)
        return MARVEL_RESULT_HERO_UNLOCK_UNAVAILABLE;
    for (size_t i = 0; i < count; ++i) {
        if (!profiles[i])
            return MARVEL_RESULT_HERO_UNLOCK_UNAVAILABLE;
        for (size_t j = 0; j < i; ++j)
            if (profiles[i] == profiles[j])
                return MARVEL_RESULT_HERO_UNLOCK_UNAVAILABLE;
    }

    const char *stage_id;
    if (!ops->get_current_stage_id(owner, &stage_id))
        return MARVEL_RESULT_HERO_UNLOCK_UNAVAILABLE;
    if (!stage_id)
        return MARVEL_RESULT_HERO_UNLOCK_UNCHANGED;
    size_t heroes;
    if (!ops->catalog_count(owner, &heroes))
        return MARVEL_RESULT_HERO_UNLOCK_UNAVAILABLE;
    /* Validate existing stable profile alignment before a first mutation;
     * never allocate missing hero rows or reorder the typed catalog. */
    for (size_t p = 0; p < count; ++p) {
        size_t saved;
        if (!ops->profile_hero_count(owner, profiles[p], &saved) || saved < heroes)
            return MARVEL_RESULT_HERO_UNLOCK_UNAVAILABLE;
    }
    bool changed = false;
    for (size_t p = 0; p < count; ++p) {
        for (size_t i = 0; i < heroes; ++i) {
            int32_t lockstate;
            if (!ops->read_lockstate(owner, profiles[p], i, &lockstate))
                goto unavailable;
            if (lockstate != LOCKSTATE_LOCKED)
                continue;
            const char *condition;
            if (!ops->catalog_unlock_condition(owner, i, &condition))
                goto unavailable;
            if (!condition || strcmp(condition, stage_id) != 0)
                continue;
            if (!ops->set_lockstate(owner, profiles[p], i, LOCKSTATE_JUST_UNLOCKED))
                return MARVEL_RESULT_HERO_UNLOCK_INCOMPLETE;
            changed = true;
        }
    }
    return changed ? MARVEL_RESULT_HERO_UNLOCK_CHANGED : MARVEL_RESULT_HERO_UNLOCK_UNCHANGED;
unavailable:
    return changed ? MARVEL_RESULT_HERO_UNLOCK_INCOMPLETE : MARVEL_RESULT_HERO_UNLOCK_UNAVAILABLE;
}
