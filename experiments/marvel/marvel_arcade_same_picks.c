#include "marvel_arcade_same_picks.h"

bool marvel_arcade_allow_same_character_picks(
    const MarvelArcadeSamePicksOps *ops, bool *allowed)
{
    bool arcade;
    int32_t slot, count, max_players;
    uint32_t limit_bits;
    int64_t signed_limit;

    if (!ops || !allowed || !ops->is_arcade_mode ||
        !ops->is_arcade_mode(ops->owner, &arcade))
        return false;
    if (arcade) {
        if (!ops->active_same_character_picks_value ||
            !ops->active_same_character_picks_value(ops->owner, &slot))
            return false;
        if (slot > 0) {
            *allowed = true;
            return true;
        }
    }

    if (!ops->character_catalog_count ||
        !ops->character_catalog_count(ops->owner, &count) ||
        count < 0 || !ops->authored_max_players ||
        !ops->authored_max_players(ops->owner, &max_players))
        return false;

    /* CLR multiplies I4 then compares signed. Do not overflow signed C. */
    limit_bits = (uint32_t)max_players * UINT32_C(2);
    signed_limit = limit_bits <= INT32_MAX ? (int64_t)limit_bits
                                         : (int64_t)limit_bits - INT64_C(4294967296);
    *allowed = (int64_t)count < signed_limit;
    return true;
}
