#include "marvel_corps_selection_owner.h"

#include <limits.h>

static bool is_new(const MarvelCorpsSelectionRow *row, bool *value)
{
    *value = false;
    const MarvelCorpsSave *s = row->cached_profile;
    if (!s)
        return true;
    bool seen;
    if (!s->contains || !row->file_id || !s->contains(s->owner, row->file_id, &seen))
        return false;
    *value = !seen;
    return true;
}

static bool is_unlocked(const MarvelCorpsSelectionRow *row, bool cheat, bool *value)
{
    *value = false;
    if (!row->cached_profile)
        return true;
    return row->unlocking_vault_id &&
           marvel_vault_item_is_unlocked(row->cached_vault, row->unlocking_vault_id,
                                         cheat, value);
}

MarvelCorpsSelectionResult marvel_corps_apply_rendered_row_edge(
    const MarvelCorpsCatalog *catalog, const MarvelCorpsRowOwner *ops,
    const MarvelCorpsSelectionRow *row, bool previous, bool active, bool cheat)
{
    if (previous == active)
        return MARVEL_CORPS_SELECTION_NO_EDGE;
    if (!ops || !row || !row->actual_item || !ops->set_row_active_latch ||
        !ops->play_row_background)
        return MARVEL_CORPS_SELECTION_UNAVAILABLE;
    void *const menu = ops->menu;
    if (!ops->set_row_active_latch(menu, row->actual_item, active))
        return MARVEL_CORPS_SELECTION_INCOMPLETE;

    if (active) {
        bool unread, unlocked;
        if (!ops->play_row_background(menu, row->actual_item, "FileListActive",
                                      false, 1.0f, "") ||
            !is_new(row, &unread))
            return MARVEL_CORPS_SELECTION_INCOMPLETE;
        if (!unread)
            return MARVEL_CORPS_SELECTION_APPLIED;
        if (!is_unlocked(row, cheat, &unlocked))
            return MARVEL_CORPS_SELECTION_INCOMPLETE;
        if (!unlocked)
            return MARVEL_CORPS_SELECTION_APPLIED;

        MarvelCorpsSelectionHost host_kind;
        const MarvelCorpsSave *host;
        if (!ops->get_local_host_save || !ops->get_local_host_save(menu, &host_kind, &host))
            return MARVEL_CORPS_SELECTION_INCOMPLETE;
        if (host_kind == MARVEL_CORPS_HOST_ABSENT)
            return MARVEL_CORPS_SELECTION_APPLIED;
        if (host_kind != MARVEL_CORPS_HOST_TYPED || !host || !host->request_save ||
            marvel_corps_mark_seen(catalog, host, row->file_id) == MARVEL_CORPS_SEEN_UNAVAILABLE ||
            !host->request_save(host->owner))
            return MARVEL_CORPS_SELECTION_INCOMPLETE;
        return MARVEL_CORPS_SELECTION_APPLIED;
    }

    bool unlocked;
    if (!is_unlocked(row, cheat, &unlocked))
        return MARVEL_CORPS_SELECTION_INCOMPLETE;
    const char *animation = "FileListLocked";
    if (unlocked) {
        bool unread;
        if (!is_new(row, &unread))
            return MARVEL_CORPS_SELECTION_INCOMPLETE;
        animation = unread ? "FileListNew" : "FileList";
    }
    return ops->play_row_background(menu, row->actual_item, animation, false, 1.0f, "")
        ? MARVEL_CORPS_SELECTION_APPLIED : MARVEL_CORPS_SELECTION_INCOMPLETE;
}

bool marvel_corps_read_selection_arrows(
    const MarvelCorpsSelectionRow *rows, size_t count, int32_t selected,
    int32_t base, int32_t max_shown, bool cheat, MarvelCorpsArrowState *out)
{
    const int64_t end = (int64_t)base + max_shown;
    if (!out || (count && !rows) || count > INT32_MAX ||
        end < INT32_MIN || end > INT32_MAX ||
        selected < -1 || (selected >= 0 && (size_t)selected >= count))
        return false;
    MarvelCorpsArrowState state = { false, false };
    for (size_t k = 0; k < count; ++k) {
        const MarvelCorpsSelectionRow *row = &rows[k];
        bool unread, unlocked;
        if (!row->actual_item || !is_new(row, &unread))
            return false;
        if (!unread)
            continue;
        if (!is_unlocked(row, cheat, &unlocked))
            return false;
        if (unlocked && ((int64_t)k < base || (int64_t)k > end)) {
            state.up_has_new = (int32_t)k < selected;
            state.down_has_new = (int32_t)k > selected;
        }
    }
    *out = state;
    return true;
}
