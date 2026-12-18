#include "marvel_story_launch_commit.h"

MarvelStoryLaunchResult marvel_story_launch_commit(
    const MarvelStoryLaunchOps *ops, void *owner, MarvelStoryLaunchRoute route,
    const MarvelStoryLaunchStage *stage, uint64_t *scratch, size_t capacity)
{
    if (!ops || !stage || !stage->handle || (capacity && !scratch) ||
        (route != MARVEL_STORY_NORMAL_CONFIRMED &&
         route != MARVEL_STORY_PROLOGUE_CONFIRMED) ||
        ((route == MARVEL_STORY_PROLOGUE_CONFIRMED) != stage->is_prologue))
        return MARVEL_STORY_LAUNCH_REJECTED;

    const bool has_intro = stage->intro && stage->intro[0];
    if (!ops->registered_count || !ops->registered_save ||
        !ops->set_last_stage_played || !ops->set_save_disabled ||
        !ops->request_save || !ops->set_current_stage ||
        !ops->switch_context_black ||
        (has_intro && !ops->set_single_intro_then_stage) ||
        (stage->is_prologue && (!ops->remove_local_guests || !ops->disconnect)) ||
        (!stage->is_prologue && (!ops->get_is_host || !ops->issue_stage_17)))
        return MARVEL_STORY_LAUNCH_REJECTED;

    size_t count, unique = 0;
    if (!ops->registered_count(owner, &count))
        return MARVEL_STORY_LAUNCH_REJECTED;
    for (size_t i = 0; i < count; ++i) {
        uint64_t handle;
        if (!ops->registered_save(owner, i, &handle))
            return MARVEL_STORY_LAUNCH_REJECTED;
        if (!handle)
            continue;
        size_t seen = 0;
        while (seen < unique && scratch[seen] != handle)
            ++seen;
        if (seen != unique)
            continue;
        if (unique == capacity)
            return MARVEL_STORY_LAUNCH_REJECTED;
        scratch[unique++] = handle;
    }

    for (size_t i = 0; i < unique; ++i) {
        const uint64_t save = scratch[i];
        if (!ops->set_last_stage_played(owner, save, stage->handle) ||
            !ops->set_save_disabled(owner, save, false) ||
            !ops->request_save(owner, save))
            return MARVEL_STORY_LAUNCH_INCOMPLETE;
    }
    if (!ops->set_current_stage(owner, stage->handle))
        return MARVEL_STORY_LAUNCH_INCOMPLETE;
    if (has_intro && !ops->set_single_intro_then_stage(owner, stage->intro))
        return MARVEL_STORY_LAUNCH_INCOMPLETE;
    if (!ops->switch_context_black(owner, has_intro ? MARVEL_STORY_CONTEXT_CUTSCENE :
                                   MARVEL_STORY_CONTEXT_STAGE, 1.f, false, true))
        return MARVEL_STORY_LAUNCH_INCOMPLETE;

    if (stage->is_prologue) {
        if (!ops->remove_local_guests(owner) || !ops->disconnect(owner, false))
            return MARVEL_STORY_LAUNCH_INCOMPLETE;
    } else {
        bool host;
        if (!ops->get_is_host(owner, &host) ||
            (host && !ops->issue_stage_17(owner, stage->handle, true, false)))
            return MARVEL_STORY_LAUNCH_INCOMPLETE;
    }
    return MARVEL_STORY_LAUNCH_DISPATCHED;
}
