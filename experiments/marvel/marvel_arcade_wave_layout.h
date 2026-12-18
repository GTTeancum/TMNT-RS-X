#ifndef MARVEL_ARCADE_WAVE_LAYOUT_H
#define MARVEL_ARCADE_WAVE_LAYOUT_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    MARVEL_WAVE_TIER_ONE = 1,
    MARVEL_WAVE_TIER_TWO_OR_THREE = 2,
    MARVEL_WAVE_TIER_FOUR_OR_MORE = 4
} MarvelWaveLayoutTier;

typedef struct {
    void *owner;
    bool (*registered_players)(void *, int32_t *); /* PlayerManager.Players.Count */
    bool (*is_arcade_mode)(void *, bool *);         /* actual GameInfo */
    bool (*active_layout_value)(void *, int32_t *); /* typed ActiveProfile[LayoutChange] */
    bool (*engine_max_players)(void *, int32_t *);  /* actual EngineSettings */
} MarvelWaveLayoutSource;

bool marvel_arcade_resolve_wave_layout(const MarvelWaveLayoutSource *,
                                       MarvelWaveLayoutTier *);

typedef enum {
    MARVEL_WAVE_LAYOUT_RESET_LIST = 0,
    MARVEL_WAVE_LAYOUT_ACTIVATING_ENTER
} MarvelWaveLayoutPhase;

typedef struct {
    void *block;
    /* The live ResetWave for supplied authored rows; uses tier as a local
     * temporary input and must not write the stored activation tier. */
    bool (*reset_with_temporary_tier)(void *, MarvelWaveLayoutTier);
    /* Existing block's real _difficulty write. Caller continues actual
     * Activating entry (wander/timer/etc.) after successful application. */
    bool (*latch_activating_tier)(void *, MarvelWaveLayoutTier);
} MarvelWaveLayoutOwner;

typedef enum {
    MARVEL_WAVE_LAYOUT_APPLIED = 0,
    MARVEL_WAVE_LAYOUT_UNAVAILABLE,
    MARVEL_WAVE_LAYOUT_INCOMPLETE
} MarvelWaveLayoutResult;

/* ResetList is entered once per actual non-editor ResetWave invocation,
 * including PostRegainFocus. ActivatingEnter only on actual state entry.
 * Do not re-sample at each wave or step, or replace the scheduler. */
MarvelWaveLayoutResult marvel_arcade_apply_wave_layout_phase(
    const MarvelWaveLayoutSource *, const MarvelWaveLayoutOwner *, MarvelWaveLayoutPhase);

#endif
