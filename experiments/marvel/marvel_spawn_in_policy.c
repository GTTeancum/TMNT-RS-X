#include "marvel_spawn_in_policy.h"

bool marvel_apply_player_spawn_in(MarvelSceneIdentity actor, MarvelSceneIdentity participant,
                                  bool spawn_at_start, bool forced, const MarvelSpawnInOps *ops)
{
    if (!actor || !participant || !ops || !ops->sample_height_at_live_xy || !ops->read_live_z ||
        !ops->write_spawn_dropping_in || !ops->set_player_info || !ops->read_cached_character_info ||
        !ops->read_spawn_dropping_in || !ops->read_selected_hero_info || !ops->read_actor_fixed_hero_info ||
        !ops->play_authored_spawn_sound || !ops->read_editor_mode || !ops->read_has_player_info ||
        !ops->read_has_cached_cutscene || !ops->enter_existing_player_state)
        return false;

    void *context = ops->ctx;
    float height;
    if (!ops->sample_height_at_live_xy(context, actor, &height))
        return false;

    bool dropping = false;
    if (spawn_at_start) {
        float z;
        if (!ops->read_live_z(context, actor, &z))
            return false;
        dropping = z > height && !forced;
    }
    if (!ops->write_spawn_dropping_in(context, actor, dropping) ||
        !ops->set_player_info(context, actor, participant))
        return false;

    MarvelSceneIdentity character_info = 0;
    if (!ops->read_cached_character_info(context, actor, &character_info))
        return false;
    if (character_info) {
        if (!ops->read_spawn_dropping_in(context, actor, &dropping))
            return false;
        if (dropping) {
            MarvelSceneIdentity selected_hero = 0;
            MarvelSceneIdentity fixed_hero = 0;
            if (!ops->read_selected_hero_info(context, participant, &selected_hero) ||
                !ops->read_actor_fixed_hero_info(context, actor, &fixed_hero))
                return false;
            if (selected_hero == fixed_hero && !forced &&
                !ops->play_authored_spawn_sound(context, character_info))
                return false;
        }
    }

    bool editor;
    if (!ops->read_editor_mode(context, &editor))
        return false;
    MarvelSpawnInEntry entry = MARVEL_SPAWN_IN_IDLE;
    if (!editor) {
        bool has_info;
        if (!ops->read_has_player_info(context, actor, &has_info))
            return false;
        if (!has_info)
            entry = MARVEL_SPAWN_IN_WAIT_FOR_PLAYER_INFO;
        else {
            bool cutscene;
            if (!ops->read_has_cached_cutscene(context, actor, &cutscene))
                return false;
            if (cutscene)
                entry = MARVEL_SPAWN_IN_EXISTING_CUTSCENE;
        }
    }
    return ops->enter_existing_player_state(context, actor, entry);
}
