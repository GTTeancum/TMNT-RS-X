#include "marvel_profile_hero_rows.h"

#include <string.h>

static bool valid(MarvelProfileHeroText text)
{
    return !text.length || text.bytes;
}

static bool equal(MarvelProfileHeroText a, MarvelProfileHeroText b)
{
    return a.length == b.length &&
           (!a.length || memcmp(a.bytes, b.bytes, a.length) == 0);
}

bool marvel_profile_reconcile_hero_rows(
    const MarvelProfileHeroCatalogRow *catalog, size_t catalog_count,
    const MarvelProfileDecodedHeroRow *read_rows, size_t read_count,
    MarvelProfileHeroProgress *live_rows, size_t live_count)
{
    if (live_count != catalog_count ||
        (catalog_count && (!catalog || !live_rows)) ||
        (read_count && !read_rows))
        return false;

    for (size_t i = 0; i < catalog_count; ++i)
        if (!valid(catalog[i].internal_name) || !valid(catalog[i].unlock_condition))
            return false;
    for (size_t i = 0; i < read_count; ++i)
        if (!valid(read_rows[i].saved_internal_name))
            return false;

    for (size_t i = 0; i < catalog_count; ++i) {
        live_rows[i].game_complete = false;
        live_rows[i].total_xp = 0;
        live_rows[i].lock_state = catalog[i].unlock_condition.length ? 0 : 1;
    }
    for (size_t i = 0; i < read_count; ++i) {
        for (size_t j = 0; j < catalog_count; ++j) {
            if (equal(catalog[j].internal_name, read_rows[i].saved_internal_name)) {
                live_rows[j] = read_rows[i].progress;
                break;
            }
        }
    }
    return true;
}
