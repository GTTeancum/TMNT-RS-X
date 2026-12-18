#include "marvel_arcade_freeplay_continues.h"

static bool freeplay(MarvelArcadeFreeplayMode mode)
{
    return mode.arcade_mode && mode.active_freeplay > 0;
}

int32_t marvel_arcade_effective_continues(MarvelArcadeFreeplayMode mode, int32_t raw)
{
    return freeplay(mode) ? 99 : raw;
}

int32_t marvel_arcade_retained_continues_after_write(
    MarvelArcadeFreeplayMode mode, int32_t raw, int32_t requested)
{
    return freeplay(mode) ? raw : requested;
}
