#ifndef MARVEL_STORY_CONTINUE_H
#define MARVEL_STORY_CONTINUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Projection of the already constructed typed MissionSelect deck.
 * Catalog-only stages without a real typed menu node must not appear.
 * This is not graph input by names or a new navigation owner. */
typedef struct {
    uint64_t node;
    const char *stage_id;    /* Authored exact dictionary key. */
    uint64_t first_previous; /* Real item PreviousStages[0], or 0 if empty. */
    bool locked;            /* Actual already-updated per-profile screen state. */
} MarvelStoryMissionNode;

typedef struct {
    bool has_profile; /* actual registered owner's typed product SaveGame */
    const char *last_story_stage_played; /* null/empty may be valid */
} MarvelStoryProfileMarker;

typedef enum {
    MARVEL_STORY_PICK_NO_PROFILE,
    MARVEL_STORY_PICK_MISSING_MARKER,
    MARVEL_STORY_PICK_UNSUPPORTED_DECK,
    MARVEL_STORY_PICK_SELECTED
} MarvelStoryPickResult;

typedef struct {
    uint64_t node;
    bool locked; /* descriptive only; the real Accept owner rechecks live state */
} MarvelStoryCursor;

/* The title supplies the actual first local-host marker; does not query
 * scores, content/menu eligibility, or whether the selected stage exists. */
bool marvel_story_continue_enabled(MarvelStoryProfileMarker local_host);

/* MissionSelect independently supplies the actual networked-host marker,
 * authored FirstStageName, and real stable node deck. No launch or writes. */
MarvelStoryPickResult marvel_story_continue_pick(
    MarvelStoryProfileMarker networked_host, const char *first_stage_name,
    const MarvelStoryMissionNode *nodes, size_t count, MarvelStoryCursor *cursor);

#endif
