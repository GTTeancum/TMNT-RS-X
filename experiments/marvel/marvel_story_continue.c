#include "marvel_story_continue.h"

#include <string.h>

bool marvel_story_continue_enabled(MarvelStoryProfileMarker local_host)
{
    return local_host.has_profile && local_host.last_story_stage_played &&
           local_host.last_story_stage_played[0];
}

MarvelStoryPickResult marvel_story_continue_pick(
    MarvelStoryProfileMarker networked_host, const char *first_stage_name,
    const MarvelStoryMissionNode *nodes, size_t count, MarvelStoryCursor *cursor)
{
    if (!cursor)
        return MARVEL_STORY_PICK_UNSUPPORTED_DECK;
    if (!networked_host.has_profile)
        return MARVEL_STORY_PICK_NO_PROFILE;
    if (!nodes || !count)
        return MARVEL_STORY_PICK_UNSUPPORTED_DECK;

    const char *saved = networked_host.last_story_stage_played;
    const bool has_saved = saved && saved[0];
    const char *key = has_saved ? saved : first_stage_name;
    if (!key || !key[0])
        return MARVEL_STORY_PICK_UNSUPPORTED_DECK;

    const MarvelStoryMissionNode *current = NULL;
    for (size_t i = 0; i < count; ++i) {
        const MarvelStoryMissionNode *row = &nodes[i];
        if (!row->node || !row->stage_id)
            return MARVEL_STORY_PICK_UNSUPPORTED_DECK;
        /* Same exact name predicate as the existing mission catalog. */
        if (strcmp(row->stage_id, key) != 0)
            continue;
        if (current)
            return MARVEL_STORY_PICK_UNSUPPORTED_DECK;
        current = row;
    }
    if (!current)
        return has_saved ? MARVEL_STORY_PICK_MISSING_MARKER :
                           MARVEL_STORY_PICK_UNSUPPORTED_DECK;

    /* A well-formed chain must end within the actual count. No substitute
     * for a missing reference/cycle; no search of siblings or unlocked nodes. */
    for (size_t visited = 0; visited < count; ++visited) {
        if (!current->locked || !current->first_previous) {
            *cursor = (MarvelStoryCursor){current->node, current->locked};
            return MARVEL_STORY_PICK_SELECTED;
        }
        const uint64_t parent = current->first_previous;
        const MarvelStoryMissionNode *previous = NULL;
        for (size_t i = 0; i < count; ++i) {
            if (nodes[i].node != parent)
                continue;
            if (previous)
                return MARVEL_STORY_PICK_UNSUPPORTED_DECK;
            previous = &nodes[i];
        }
        if (!previous)
            return MARVEL_STORY_PICK_UNSUPPORTED_DECK;
        current = previous;
    }
    return MARVEL_STORY_PICK_UNSUPPORTED_DECK;
}
