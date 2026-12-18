#ifndef MARVEL_ARCADE_SAME_PICKS_H
#define MARVEL_ARCADE_SAME_PICKS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    void *owner;
    bool (*is_arcade_mode)(void *, bool *);
    bool (*active_same_character_picks_value)(void *, int32_t *);
    bool (*character_catalog_count)(void *, int32_t *);
    bool (*authored_max_players)(void *, int32_t *);
} MarvelArcadeSamePicksOps;

/* Existing character-select owner calls at its original decision sites.
 * False means the required live inputs are unavailable (not "deny picks").
 * A true permit only bypasses cross-player duplicate handling. */
bool marvel_arcade_allow_same_character_picks(
    const MarvelArcadeSamePicksOps *, bool *);

#endif
