#ifndef MARVEL_ARCADE_FREEPLAY_CONTINUES_H
#define MARVEL_ARCADE_FREEPLAY_CONTINUES_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool arcade_mode;
    int32_t active_freeplay; /* actual ActiveProfile[Freeplay], not LocalProfile */
} MarvelArcadeFreeplayMode;

/* Pure policy for the existing arcade session credit owner. The integer
 * input/output is the owner's raw retained field, not a save or UI value. */
int32_t marvel_arcade_effective_continues(MarvelArcadeFreeplayMode, int32_t raw);
int32_t marvel_arcade_retained_continues_after_write(
    MarvelArcadeFreeplayMode, int32_t raw, int32_t requested);

#endif
