#include "marvel_arcade_launch_local.h"

MarvelArcadeLocalResult marvel_arcade_apply_local_edit_prefix(
    const MarvelArcadeLocalEditOps *ops)
{
    if (!ops || !ops->get_typed_local_save)
        return MARVEL_ARCADE_LOCAL_UNAVAILABLE;
    void *const owner = ops->owner;
    uint64_t save;
    if (!ops->get_typed_local_save(owner, &save))
        return MARVEL_ARCADE_LOCAL_UNAVAILABLE;
    if (!save)
        return MARVEL_ARCADE_LOCAL_NO_ACTION;
    bool dirty;
    if (!ops->get_modifiers_changed || !ops->get_modifiers_changed(owner, &dirty))
        return MARVEL_ARCADE_LOCAL_UNAVAILABLE;
    if (!dirty)
        return MARVEL_ARCADE_LOCAL_NO_ACTION;
    if (!ops->get_menu_row_value || !ops->set_local_profile_value ||
        !ops->copy_local_profile_to_active || !ops->set_save_disabled || !ops->request_save)
        return MARVEL_ARCADE_LOCAL_UNAVAILABLE;

    for (int32_t i = 0; i < MARVEL_ARCADE_SETTING_COUNT; ++i) {
        int32_t value;
        if (!ops->get_menu_row_value(owner, i, &value))
            return i != 0 ? MARVEL_ARCADE_LOCAL_INCOMPLETE : MARVEL_ARCADE_LOCAL_UNAVAILABLE;
        if (!ops->set_local_profile_value(owner, i, value))
            return MARVEL_ARCADE_LOCAL_INCOMPLETE;
    }
    if (!ops->copy_local_profile_to_active(owner) ||
        !ops->set_save_disabled(owner, save, false) ||
        !ops->request_save(owner, save, true))
        return MARVEL_ARCADE_LOCAL_INCOMPLETE;
    return MARVEL_ARCADE_LOCAL_PREFIX_APPLIED;
}

MarvelArcadeLocalResult marvel_arcade_handoff_local_stage(
    const MarvelArcadeLocalLaunchOps *ops, uint64_t stage)
{
    if (!ops || !stage || !ops->copy_local_profile_to_active ||
        !ops->clear_current_stage || !ops->get_authored_arcade_continues ||
        !ops->get_active_arcade_difficulty || !ops->set_session_continues ||
        !ops->registered_player_count || !ops->registered_player_at ||
        !ops->reset_registered_arcade_player || !ops->switch_local_stage ||
        !ops->stop_character_select_vo)
        return MARVEL_ARCADE_LOCAL_UNAVAILABLE;
    void *const owner = ops->owner;
    MarvelArcadeContinues continues;
    int32_t difficulty;
    if (!ops->copy_local_profile_to_active(owner) ||
        !ops->clear_current_stage(owner) ||
        !ops->get_authored_arcade_continues(owner, &continues) ||
        !ops->get_active_arcade_difficulty(owner, &difficulty))
        return MARVEL_ARCADE_LOCAL_INCOMPLETE;
    const int32_t count = difficulty == 0 ? continues.easy :
                          difficulty == 1 ? continues.normal :
                          difficulty == 2 ? continues.hard : 0;
    size_t players;
    if (!ops->set_session_continues(owner, count) ||
        !ops->registered_player_count(owner, &players))
        return MARVEL_ARCADE_LOCAL_INCOMPLETE;
    for (size_t i = 0; i < players; ++i) {
        uint64_t id;
        if (!ops->registered_player_at(owner, i, &id) || !id ||
            !ops->reset_registered_arcade_player(owner, id))
            return MARVEL_ARCADE_LOCAL_INCOMPLETE;
    }
    if (!ops->switch_local_stage(owner, stage, true, false) ||
        !ops->stop_character_select_vo(owner))
        return MARVEL_ARCADE_LOCAL_INCOMPLETE;
    return MARVEL_ARCADE_LOCAL_STAGE_HANDOFF_APPLIED;
}
