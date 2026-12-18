#ifndef MARVEL_CORPS_SELECTION_OWNER_H
#define MARVEL_CORPS_SELECTION_OWNER_H

#include "marvel_corps_seen.h"

typedef struct {
    uint64_t actual_item;
    const SaveGuid *file_id, *unlocking_vault_id;
    const MarvelCorpsSave *cached_profile;
    const MarvelVaultView *cached_vault;
} MarvelCorpsSelectionRow;

typedef enum {
    MARVEL_CORPS_HOST_ABSENT = 0,
    MARVEL_CORPS_HOST_NOT_TYPED,
    MARVEL_CORPS_HOST_TYPED
} MarvelCorpsSelectionHost;

typedef struct {
    void *menu;
    bool (*set_row_active_latch)(void *, uint64_t actual_item, bool);
    bool (*play_row_background)(void *, uint64_t actual_item,
                                const char *animation, bool keep_frame,
                                float speed, const char *requester);
    bool (*get_local_host_save)(void *, MarvelCorpsSelectionHost *, const MarvelCorpsSave **);
} MarvelCorpsRowOwner;

typedef enum {
    MARVEL_CORPS_SELECTION_NO_EDGE = 0,
    MARVEL_CORPS_SELECTION_APPLIED,
    MARVEL_CORPS_SELECTION_UNAVAILABLE,
    MARVEL_CORPS_SELECTION_INCOMPLETE
} MarvelCorpsSelectionResult;

/* Original row Render edge only: after this very row's base Render and
 * before its icon draw. Use the actual selected/ready/focus/render-active
 * boolean supplied by existing SelectionMenuControl; never infer from
 * the current index or run a separate draw pass. */
MarvelCorpsSelectionResult marvel_corps_apply_rendered_row_edge(
    const MarvelCorpsCatalog *, const MarvelCorpsRowOwner *,
    const MarvelCorpsSelectionRow *, bool latched_active, bool rendered_active,
    bool cheat_unlock_vault);

typedef struct {
    bool up_has_new, down_has_new;
} MarvelCorpsArrowState;

/* Externally admitted SetupSelectionControl or HasChanged arrow read.
 * selected_ref_index is original IndexOf (can be -1). BasePosition and
 * MaxShownItems come from the live list owner. Actual row order only. */
bool marvel_corps_read_selection_arrows(
    const MarvelCorpsSelectionRow *live_rows, size_t live_count,
    int32_t selected_ref_index, int32_t base_position, int32_t max_shown,
    bool cheat_unlock_vault, MarvelCorpsArrowState *);

#endif
