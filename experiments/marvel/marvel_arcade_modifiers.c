#include "marvel_arcade_modifiers.h"

#include <string.h>

enum { CONCENTRATION = 2, HARD_FOCUS = 5 };

static const char *const setting_names[MARVEL_ARCADE_SETTING_COUNT] = {
    "Difficulty", "Freeplay", "Concentration", "SameCharacterPicks",
    "OldSchoolSuper", "HardFocus", "FasterEnemies", "DoubleHPEnemies",
    "NoRefill", "Vampire", "LayoutChange"
};

bool marvel_arcade_modifier_unlocked(
    const MarvelArcadeVaultRow *items, size_t count, const MarvelVaultView *save,
    int32_t setting, bool cheat, bool *unlocked)
{
    if ((count && !items) || !save || !unlocked ||
        setting < 0 || setting >= MARVEL_ARCADE_SETTING_COUNT)
        return false;
    const char *name = setting_names[setting];
    const size_t length = strlen(name);
    for (size_t i = 0; i < count; ++i) {
        if (items[i].name_length && !items[i].name_bytes)
            return false;
        if (items[i].name_length != length ||
            memcmp(items[i].name_bytes, name, length) != 0)
            continue;
        return marvel_vault_item_is_unlocked(save, &items[i].id, cheat, unlocked);
    }
    *unlocked = true;
    return true;
}

MarvelArcadeModifiersResult marvel_arcade_refresh_modifier_access(
    const MarvelArcadeVaultRow *items, size_t count,
    const MarvelArcadeModifierOwner *ops, bool cheat)
{
    if (!ops || !ops->typed_local_host_vault)
        return MARVEL_ARCADE_MODIFIERS_UNAVAILABLE;
    const MarvelVaultView *save;
    void *const owner = ops->owner;
    if (!ops->typed_local_host_vault(owner, &save))
        return MARVEL_ARCADE_MODIFIERS_UNAVAILABLE;
    if (!save)
        return MARVEL_ARCADE_MODIFIERS_NO_TYPED_PROFILE;
    if ((count && !items) || !ops->set_live_row_disabled ||
        !ops->get_live_row_value || !ops->set_live_row_value ||
        !ops->apply_switch_animation || !ops->set_local_profile_value)
        return MARVEL_ARCADE_MODIFIERS_UNAVAILABLE;

    for (int32_t i = 0; i < MARVEL_ARCADE_SETTING_COUNT; ++i) {
        bool unlocked;
        if (!marvel_arcade_modifier_unlocked(items, count, save, i, cheat, &unlocked))
            return i > 0 ? MARVEL_ARCADE_MODIFIERS_INCOMPLETE
                         : MARVEL_ARCADE_MODIFIERS_UNAVAILABLE;
        if (!ops->set_live_row_disabled(owner, i, !unlocked))
            return MARVEL_ARCADE_MODIFIERS_INCOMPLETE;
        if (!unlocked) {
            int32_t live;
            if (!ops->get_live_row_value(owner, i, &live))
                return MARVEL_ARCADE_MODIFIERS_INCOMPLETE;
            if (live != 0 &&
                (!ops->set_live_row_value(owner, i, 0) ||
                 !ops->apply_switch_animation(owner, i, true) ||
                 !ops->set_local_profile_value(owner, i, 0)))
                return MARVEL_ARCADE_MODIFIERS_INCOMPLETE;
        }
    }
    return MARVEL_ARCADE_MODIFIERS_APPLIED;
}

MarvelArcadeModifiersResult marvel_arcade_modifier_row_changed(
    const MarvelArcadeModifierOwner *ops, int32_t changed)
{
    if (!ops || !ops->set_edit_dirty ||
        changed < 0 || changed >= MARVEL_ARCADE_SETTING_COUNT)
        return MARVEL_ARCADE_MODIFIERS_UNAVAILABLE;
    void *const owner = ops->owner;
    const int32_t opposing = changed == CONCENTRATION ? HARD_FOCUS
                            : changed == HARD_FOCUS ? CONCENTRATION : -1;
    if (opposing >= 0) {
        if (!ops->get_live_row_value || !ops->set_live_row_value ||
            !ops->apply_switch_animation)
            return MARVEL_ARCADE_MODIFIERS_UNAVAILABLE;
        int32_t before, after;
        if (!ops->get_live_row_value(owner, opposing, &before))
            return MARVEL_ARCADE_MODIFIERS_UNAVAILABLE;
        if (!ops->set_live_row_value(owner, opposing, 0) ||
            !ops->get_live_row_value(owner, opposing, &after) ||
            !ops->apply_switch_animation(owner, opposing, after != before))
            return MARVEL_ARCADE_MODIFIERS_INCOMPLETE;
    }
    return ops->set_edit_dirty(owner) ? MARVEL_ARCADE_MODIFIERS_APPLIED
                                      : MARVEL_ARCADE_MODIFIERS_INCOMPLETE;
}
