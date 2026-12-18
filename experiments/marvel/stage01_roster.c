#include "stage01_roster.h"

size_t marvel_ny_ready_hero_count(const MarvelNYHeroData *heroes, size_t n)
{
    size_t ready = 0;
    if (!heroes)
        return 0;
    for (size_t i = 0; i < n; ++i)
        if (heroes[i].slot_used && heroes[i].character_index >= 0 && heroes[i].palette_index >= 0)
            ++ready;
    return ready;
}

MarvelStage01Id marvel_ny_seat_get_player(const MarvelNYSeatActor *list, size_t n)
{
    if (!list || !n)
        return 0;
    for (size_t i = 0; i < n; ++i)
        if (list[i].actor && list[i].active_player_object)
            return list[i].actor;
    for (size_t i = 0; i < n; ++i)
        if (list[i].actor && list[i].active)
            return list[i].actor;
    return list[0].actor;
}

bool marvel_ny_prepare_character_catalog(const MarvelNYCatalogOps *o, unsigned max)
{
    if (!o || !max || !o->global_content_scope || !o->character_count || !o->character ||
        !o->init_character || !o->add_global_pool || !o->global_content_scope(o->world, true))
        return false;
    const size_t n = o->character_count(o->world);
    bool ok = n != 0;
    for (size_t i = 0; ok && i < n; ++i) {
        MarvelNYHeroData h = {0};
        ok = o->character(o->world, i, &h) && h.info && o->init_character(o->world, h.info);
    }
    for (size_t i = 0; ok && i < n; ++i) {
        MarvelNYHeroData h = {0};
        ok = o->character(o->world, i, &h) && h.actor_template && h.actor_template[0] &&
             o->add_global_pool(o->world, h.actor_template, max);
    }
    return o->global_content_scope(o->world, false) && ok;
}

static bool spawn_ops(const MarvelNYSpawnOps *o)
{
    return o && o->view && o->get_template && o->ordinary_spawn_point &&
           o->take_from_pool && o->release_pool_scope && o->set_scene &&
           o->scene_append && o->set_spawn_properties && o->actor_init &&
           o->actor_reset && o->actor_post_reset && o->actor_load && o->actor_spawned &&
           o->set_player_index && o->insert_seat_actor && o->sort_scene_seats &&
           o->spawn_in && o->reset_body_prediction && o->current_hero_index &&
           o->set_active && o->send_spawn_message_17;
}

static bool pool_spawn(const MarvelNYSpawnOps *o, const char *path, MarvelNYPosition pos,
                       MarvelStage01Id *actor)
{
    MarvelNYPoolObject obj = {0};
    if (!o->take_from_pool(o->world, path, &obj))
        return false; /* native scope not held on failure */
    const bool ok = obj.entry && obj.actor &&
                    o->set_scene(o->world, obj.actor) &&
                    o->scene_append(o->world, obj) &&
                    o->set_spawn_properties(o->world, obj.actor, pos) &&
                    (obj.initialized || o->actor_init(o->world, obj.actor)) &&
                    o->set_scene(o->world, obj.actor) &&
                    o->actor_reset(o->world, obj.actor) &&
                    o->actor_post_reset(o->world, obj.actor) &&
                    o->actor_load(o->world, obj.actor) &&
                    o->actor_spawned(o->world, obj.actor);
    if (!o->release_pool_scope(o->world) || !ok)
        return false;
    *actor = obj.actor;
    return true;
}

MarvelNYSpawnResult marvel_ny_spawn_seat_pair(const MarvelNYSpawnOps *o, MarvelStage01Id seat,
        MarvelNYPosition pos, bool at_spawn, bool force, MarvelStage01Id out[2])
{
    MarvelNYSpawnView v = {0};
    const char *path = NULL;
    unsigned hero;
    if (!out || !seat || !spawn_ops(o) || !o->view(o->world, seat, &v))
        return MARVEL_NY_SPAWN_INCOMPLETE;
    out[0] = out[1] = 0;
    if (!v.initialized || v.joining_network || (!v.spawner_enabled && !force))
        return MARVEL_NY_SPAWN_REJECTED;
    if (!v.is_local || v.hero_limit != 2)
        return MARVEL_NY_SPAWN_INCOMPLETE;
    if (!o->get_template(o->world, seat, 0, &path))
        return MARVEL_NY_SPAWN_INCOMPLETE;
    if (!path || !path[0] || v.already_mapped || !v.can_currently_spawn)
        return MARVEL_NY_SPAWN_REJECTED;
    if (pos.x == 0.0f && pos.y == 0.0f && pos.z == 0.0f &&
        !o->ordinary_spawn_point(o->world, seat, at_spawn, &pos))
        return MARVEL_NY_SPAWN_INCOMPLETE;
    for (unsigned slot = 0; slot < 2; ++slot) {
        path = NULL;
        if (!o->get_template(o->world, seat, slot, &path) || !path || !path[0] ||
            !pool_spawn(o, path, pos, &out[slot]) ||
            (slot == 1 && out[0] == out[1]) ||
            !o->set_player_index(o->world, out[slot], slot) ||
            !o->insert_seat_actor(o->world, seat, out[slot], slot == 0) ||
            (slot == 0 && !o->sort_scene_seats(o->world)) ||
            !o->spawn_in(o->world, seat, out[slot], at_spawn, force) ||
            !o->reset_body_prediction(o->world, out[slot]))
            return MARVEL_NY_SPAWN_INCOMPLETE;
    }
    if (!o->current_hero_index(o->world, seat, &hero) || hero >= 2)
        return MARVEL_NY_SPAWN_INCOMPLETE;
    for (unsigned slot = 0; slot < 2; ++slot)
        if (!o->set_active(o->world, out[slot], slot == hero))
            return MARVEL_NY_SPAWN_INCOMPLETE;
    return o->send_spawn_message_17(o->world, seat) ? MARVEL_NY_SPAWN_OK : MARVEL_NY_SPAWN_INCOMPLETE;
}

static bool swap_ops(const MarvelNYSwapOps *o)
{
    return o && o->view && o->clear_swap_buffer && o->hero_data && o->mapped_actor &&
           o->normal_swap_energy && o->partner_ko_sound && o->validated_team_target &&
           o->set_current_hero && o->set_just_swapped && o->swap_exit_and_menu_sounds &&
           o->activate_mapped_hero && o->hud_on_switch;
}

MarvelNYSwapResult marvel_ny_local_tap_swap(const MarvelNYSwapOps *o, MarvelStage01Id outgoing)
{
    MarvelNYSwapView v = {0};
    MarvelNYHeroData h = {0};
    MarvelStage01Id incoming = 0, target = 0;
    bool active = false, reserve_ok = false;
    if (!outgoing || !swap_ops(o) || !o->view(o->world, outgoing, &v) || !v.seat)
        return MARVEL_NY_SWAP_INCOMPLETE;
    if (v.hero_limit <= 1 || !(v.action_back_buffer > 0.0f) || !v.controller_action_released)
        return MARVEL_NY_SWAP_NO_ACTION;
    if (v.hero_limit != 2 || v.current_hero >= v.hero_limit ||
        !o->clear_swap_buffer(o->world, outgoing))
        return MARVEL_NY_SWAP_INCOMPLETE;
    const unsigned next = (v.current_hero + 1) % v.hero_limit;
    if (!o->hero_data(o->world, v.seat, next, &h))
        return MARVEL_NY_SWAP_INCOMPLETE;
    if (!v.cutscene_owned && !v.just_swapped && !h.disabled && (!h.slot_used || h.hp > 0)) {
        if (!o->mapped_actor(o->world, v.seat, next, &incoming, &active))
            return MARVEL_NY_SWAP_INCOMPLETE;
        if (incoming && !active && !o->normal_swap_energy(o->world, outgoing, &reserve_ok))
            return MARVEL_NY_SWAP_INCOMPLETE;
    }
    if (!reserve_ok) {
        if (h.slot_used && h.hp <= 0 && !o->partner_ko_sound(o->world, outgoing))
            return MARVEL_NY_SWAP_INCOMPLETE;
        return MARVEL_NY_SWAP_REJECTED;
    }
    if (!o->validated_team_target(o->world, outgoing, &target) ||
        !o->set_current_hero(o->world, v.seat, next) ||
        !o->set_just_swapped(o->world, v.seat, true) ||
        !o->mapped_actor(o->world, v.seat, next, &incoming, &active))
        return MARVEL_NY_SWAP_INCOMPLETE;
    if (incoming && (!o->swap_exit_and_menu_sounds(o->world, outgoing) ||
                     !o->activate_mapped_hero(o->world, incoming, outgoing, target)))
        return MARVEL_NY_SWAP_INCOMPLETE;
    return o->hud_on_switch(o->world, v.seat) ? MARVEL_NY_SWAP_ACCEPTED : MARVEL_NY_SWAP_INCOMPLETE;
}

bool marvel_ny_swap_post(const MarvelNYSwapOps *o, MarvelStage01Id seat, float freeze)
{
    if (freeze > 0.0f || !seat)
        return true;
    return o && o->set_just_swapped && o->set_just_swapped(o->world, seat, false);
}
