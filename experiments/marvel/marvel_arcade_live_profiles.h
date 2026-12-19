#ifndef MARVEL_ARCADE_LIVE_PROFILES_H
#define MARVEL_ARCADE_LIVE_PROFILES_H

#include <stdbool.h>
#include <stdint.h>

#include "marvel_arcade_modifiers.h"

typedef struct {
    int32_t value[MARVEL_ARCADE_SETTING_COUNT];
} MarvelArcadeLiveProfile;

/* One backing object under the actual game's CustomGameConfig lifetime.
 * Local and Active are stable, distinct subobjects, not save slots. */
typedef struct {
    MarvelArcadeLiveProfile local;
    MarvelArcadeLiveProfile active;
} MarvelArcadeLiveProfiles;

/* Only the true config initialization/Reset edge. Not scene or SaveGame.Reset. */
void marvel_arcade_live_profiles_reset(MarvelArcadeLiveProfiles *);
bool marvel_arcade_live_local_value(const MarvelArcadeLiveProfiles *, int32_t slot, int32_t *);
bool marvel_arcade_live_set_local(MarvelArcadeLiveProfiles *, int32_t slot, int32_t value);
bool marvel_arcade_live_active_value(const MarvelArcadeLiveProfiles *, int32_t slot, int32_t *);
/* Existing accepted local menu commit/Stage start only. Copy values in
 * place; the addresses of both profiles remain unchanged. */
bool marvel_arcade_live_commit_local(MarvelArcadeLiveProfiles *);

/* One already decoded/reached CustomGameProfile.Read row, from the real
 * typed owner. Apply in source order, after its actual Enum.TryParse.
 * Unknown rows are consumed by the caller and leave Local unchanged.
 * Never use as a file/envelope/receipt validator. */
bool marvel_arcade_live_overlay_local(
    MarvelArcadeLiveProfiles *, bool recognized, int32_t slot, uint8_t value);

/* arcade_mode is a fresh observation of actual GameInfo, not stored here.
 * Difficulty slot 0 is always active in Arcade; use active_value for its
 * real signed value. Non-Arcade returns false without a slot read. */
bool marvel_arcade_live_is_modifier_active(
    const MarvelArcadeLiveProfiles *, bool arcade_mode, int32_t slot, bool *);

#endif
