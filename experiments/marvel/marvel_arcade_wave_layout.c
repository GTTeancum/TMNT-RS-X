#include "marvel_arcade_wave_layout.h"

bool marvel_arcade_resolve_wave_layout(const MarvelWaveLayoutSource *source,
                                       MarvelWaveLayoutTier *out)
{
    if (!source || !out || !source->registered_players || !source->is_arcade_mode)
        return false;
    void *const owner = source->owner;
    int32_t registered;
    bool arcade;
    if (!source->registered_players(owner, &registered) ||
        !source->is_arcade_mode(owner, &arcade))
        return false;
    if (arcade) {
        int32_t value;
        if (!source->active_layout_value || !source->active_layout_value(owner, &value))
            return false;
        if (value > 0) {
            /* Stock first checks IsActive then reads ActiveProfile again. */
            if (!source->active_layout_value(owner, &value))
                return false;
            switch (value) {
                case 1: *out = MARVEL_WAVE_TIER_ONE; return true;
                case 2: *out = MARVEL_WAVE_TIER_TWO_OR_THREE; return true;
                case 3: *out = MARVEL_WAVE_TIER_FOUR_OR_MORE; return true;
                default: break;
            }
        }
    }

    int32_t maximum;
    if (!source->engine_max_players || !source->engine_max_players(owner, &maximum))
        return false;
    /* Signed ParisMath.Clamp with min=0; inverted bounds collapse to min. */
    if (maximum < 0)
        maximum = 0;
    const int32_t clamped = registered < 0 ? 0 : registered > maximum ? maximum : registered;
    *out = clamped <= 1 ? MARVEL_WAVE_TIER_ONE :
           clamped <= 3 ? MARVEL_WAVE_TIER_TWO_OR_THREE : MARVEL_WAVE_TIER_FOUR_OR_MORE;
    return true;
}

MarvelWaveLayoutResult marvel_arcade_apply_wave_layout_phase(
    const MarvelWaveLayoutSource *source, const MarvelWaveLayoutOwner *owner,
    MarvelWaveLayoutPhase phase)
{
    if (!owner)
        return MARVEL_WAVE_LAYOUT_UNAVAILABLE;
    bool (*apply)(void *, MarvelWaveLayoutTier);
    switch (phase) {
        case MARVEL_WAVE_LAYOUT_RESET_LIST:
            apply = owner->reset_with_temporary_tier;
            break;
        case MARVEL_WAVE_LAYOUT_ACTIVATING_ENTER:
            apply = owner->latch_activating_tier;
            break;
        default: return MARVEL_WAVE_LAYOUT_UNAVAILABLE;
    }
    MarvelWaveLayoutTier tier;
    if (!apply || !marvel_arcade_resolve_wave_layout(source, &tier))
        return MARVEL_WAVE_LAYOUT_UNAVAILABLE;
    return apply(owner->block, tier) ? MARVEL_WAVE_LAYOUT_APPLIED
                                    : MARVEL_WAVE_LAYOUT_INCOMPLETE;
}
