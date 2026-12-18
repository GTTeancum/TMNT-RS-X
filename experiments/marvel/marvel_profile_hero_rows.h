#ifndef MARVEL_PROFILE_HERO_ROWS_H
#define MARVEL_PROFILE_HERO_ROWS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Exact bytes in one canonical, lossless representation of decoded .NET text.
 * Use explicit lengths (including embedded NUL), no case-fold/normalization.
 * This is a logical view, not a serialization encoding or wire format. */
typedef struct {
    const unsigned char *bytes;
    size_t length;
} MarvelProfileHeroText;

typedef struct {
    MarvelProfileHeroText internal_name;
    MarvelProfileHeroText unlock_condition;
} MarvelProfileHeroCatalogRow;

/* The three fields actually consumed by HeroInfo.Read. Not the native actor
 * roster, runtime HP, palette availability or ArcadeScore/Score state. */
typedef struct {
    bool game_complete;
    int32_t total_xp;
    uint8_t lock_state;
} MarvelProfileHeroProgress;

typedef struct {
    MarvelProfileHeroText saved_internal_name;
    MarvelProfileHeroProgress progress;
} MarvelProfileDecodedHeroRow;

/* Project a fresh/reset profile with decoded file rows applied in read order.
 * Supply the observed current CharacterManager list, not filenames or sort
 * keys. The owning provider controls catalog lifetime and commits the product
 * profile; callers must not expose this list until full profile read succeeds.
 *
 * For an empty/profile reset use zero decoded rows. A nonempty, already
 * decoded row must represent a complete HeroInfo read even if its name no
 * longer exists. At equal names the first catalog row matches; the last saved
 * occurrence supplies its progress. Capacity is exact, arrays nonoverlapping.
 * False denotes invalid inputs to this projection, never a SaveGame load result. */
bool marvel_profile_reconcile_hero_rows(
    const MarvelProfileHeroCatalogRow *catalog, size_t catalog_count,
    const MarvelProfileDecodedHeroRow *read_rows, size_t read_count,
    MarvelProfileHeroProgress *live_rows, size_t live_count);

#endif
