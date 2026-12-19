#include "marvel_arcade_live_profiles.h"

static bool slot_valid(int32_t slot)
{
    return slot >= 0 && slot < MARVEL_ARCADE_SETTING_COUNT;
}

static void reset_profile(MarvelArcadeLiveProfile *profile)
{
    for (int32_t i = 0; i < MARVEL_ARCADE_SETTING_COUNT; ++i)
        profile->value[i] = 0;
    profile->value[0] = 1;
}

void marvel_arcade_live_profiles_reset(MarvelArcadeLiveProfiles *p)
{
    if (p) {
        reset_profile(&p->local);
        reset_profile(&p->active);
    }
}

bool marvel_arcade_live_local_value(const MarvelArcadeLiveProfiles *p, int32_t slot, int32_t *out)
{
    if (!p || !out || !slot_valid(slot))
        return false;
    *out = p->local.value[slot];
    return true;
}

bool marvel_arcade_live_set_local(MarvelArcadeLiveProfiles *p, int32_t slot, int32_t value)
{
    if (!p || !slot_valid(slot))
        return false;
    p->local.value[slot] = value;
    return true;
}

bool marvel_arcade_live_active_value(const MarvelArcadeLiveProfiles *p, int32_t slot, int32_t *out)
{
    if (!p || !out || !slot_valid(slot))
        return false;
    *out = p->active.value[slot];
    return true;
}

bool marvel_arcade_live_commit_local(MarvelArcadeLiveProfiles *p)
{
    if (!p)
        return false;
    for (int32_t i = 0; i < MARVEL_ARCADE_SETTING_COUNT; ++i)
        p->active.value[i] = p->local.value[i];
    return true;
}

bool marvel_arcade_live_overlay_local(
    MarvelArcadeLiveProfiles *p, bool recognized, int32_t slot, uint8_t value)
{
    return p && (!recognized || marvel_arcade_live_set_local(p, slot, value));
}

bool marvel_arcade_live_is_modifier_active(
    const MarvelArcadeLiveProfiles *p, bool arcade_mode, int32_t slot, bool *out)
{
    if (!p || !out)
        return false;
    if (!arcade_mode) {
        *out = false;
        return true;
    }
    if (slot == 0) {
        *out = true;
        return true;
    }
    if (!slot_valid(slot))
        return false;
    *out = p->active.value[slot] > 0;
    return true;
}
