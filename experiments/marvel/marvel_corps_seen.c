#include "marvel_corps_seen.h"
#include <string.h>

MarvelCorpsSeenWrite marvel_corps_mark_seen(const MarvelCorpsCatalog *catalog,
                                          const MarvelCorpsSave *save, const SaveGuid *id)
{
    bool found;
    if (!save || !id || !save->contains || !save->contains(save->owner, id, &found))
        return MARVEL_CORPS_SEEN_UNAVAILABLE;
    if (found)
        return MARVEL_CORPS_SEEN_ALREADY;
    if (!catalog || (catalog->count && !catalog->ids))
        return MARVEL_CORPS_SEEN_UNAVAILABLE;
    for (size_t i = 0; i < catalog->count; ++i) {
        if (memcmp(catalog->ids[i].b, id->b, sizeof id->b) != 0)
            continue;
        if (!save->append || !save->append(save->owner, id))
            return MARVEL_CORPS_SEEN_UNAVAILABLE;
        return MARVEL_CORPS_SEEN_APPENDED;
    }
    return MARVEL_CORPS_SEEN_NOT_AUTHORED;
}

bool marvel_corps_on_selected(const MarvelCorpsCatalog *catalog, const MarvelCorpsSave *cached,
                              const MarvelVaultView *cached_vault, const MarvelCorpsSave *host,
                              const SaveGuid *file_id, const SaveGuid *unlocking_item_id,
                              bool cheat_unlock_vault)
{
    if (!cached)
        return true;
    bool seen, unlocked;
    if (!file_id || !cached->contains || !cached->contains(cached->owner, file_id, &seen))
        return false;
    if (seen)
        return true;
    if (!unlocking_item_id ||
        !marvel_vault_item_is_unlocked(cached_vault, unlocking_item_id, cheat_unlock_vault, &unlocked))
        return false;
    if (!unlocked || !host)
        return true;
    if (!host->request_save ||
        marvel_corps_mark_seen(catalog, host, file_id) == MARVEL_CORPS_SEEN_UNAVAILABLE)
        return false;
    /* SetCorpsFileSeen is void. Even if this distinct host already had
     * the file, the selected path sets RequestSave after the call. */
    return host->request_save(host->owner);
}
