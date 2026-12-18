#include "marvel_arcade_enemy_hp.h"

#include <limits.h>

static bool modifier(MarvelArcadeEnemyHPMode mode)
{
    return mode.arcade_mode && mode.active_double_hp > 0;
}

static int32_t from_word(uint32_t word)
{
    return word <= INT32_MAX ? (int32_t)word : -1 - (int32_t)(UINT32_MAX - word);
}

static uint32_t bonus_slot(MarvelArcadeEnemyHPMode mode)
{
    return mode.effective_difficulty == 2 || modifier(mode) ? 1u : 0u;
}

static int32_t scale_add(int32_t base, int32_t count, uint32_t bonus, int32_t gain)
{
    return from_word((uint32_t)base + ((uint32_t)count - 1u + bonus) * (uint32_t)gain);
}

MarvelArcadeEnemyHPResult marvel_arcade_compute_enemy_hp(
    const MarvelArcadeEnemyHPOps *ops, MarvelEnemyOriginalHP *state,
    MarvelEnemyHPComputePhase phase, MarvelArcadeEnemyHPMode mode, int32_t authored_multiplier)
{
    if (!ops || !state || !ops->get_max_hp || !ops->set_max_hp ||
        (phase != MARVEL_ENEMY_INITIAL_COMPUTE_AFTER_BASE_INIT &&
         phase != MARVEL_ENEMY_RECOMPUTE_BEFORE_BASE_RESET))
        return MARVEL_ARCADE_HP_UNAVAILABLE;
    if (!state->captured) {
        if (phase != MARVEL_ENEMY_INITIAL_COMPUTE_AFTER_BASE_INIT ||
            !ops->get_max_hp(ops->owner, &state->original_max_hp))
            return MARVEL_ARCADE_HP_UNAVAILABLE;
        state->captured = true;
    }
    if (!ops->set_max_hp(ops->owner, state->original_max_hp))
        return MARVEL_ARCADE_HP_INCOMPLETE;
    if (modifier(mode)) {
        int32_t current_max;
        bool allows;
        if (!ops->get_max_hp(ops->owner, &current_max))
            return MARVEL_ARCADE_HP_INCOMPLETE;
        if (current_max > 1) {
            if (!ops->can_apply_ordinary_scale ||
                !ops->can_apply_ordinary_scale(ops->owner, &allows))
                return MARVEL_ARCADE_HP_INCOMPLETE;
            if (allows &&
                (!ops->get_max_hp(ops->owner, &current_max) ||
                 !ops->set_max_hp(ops->owner,
                                  from_word((uint32_t)current_max * (uint32_t)authored_multiplier))))
                return MARVEL_ARCADE_HP_INCOMPLETE;
        }
    }
    return MARVEL_ARCADE_HP_APPLIED;
}

MarvelArcadeEnemyHPResult marvel_arcade_compute_boss_entry_hp(
    const MarvelArcadeEnemyHPOps *ops, bool authority,
    MarvelArcadeEnemyHPMode mode, MarvelBossExtraPlayerHP gain)
{
    if (!authority)
        return MARVEL_ARCADE_HP_NO_ACTION;
    if (!ops || !ops->get_max_hp || !ops->set_max_hp || !ops->set_hp ||
        !ops->registered_player_count || !ops->get_armor_max)
        return MARVEL_ARCADE_HP_UNAVAILABLE;
    void *const owner = ops->owner;
    int32_t hp, count, armor, threshold;
    if (!ops->get_max_hp(owner, &hp) || !ops->registered_player_count(owner, &count))
        return MARVEL_ARCADE_HP_UNAVAILABLE;
    if (!ops->set_max_hp(owner, scale_add(hp, count, bonus_slot(mode), gain.hp)) ||
        !ops->get_max_hp(owner, &hp) || !ops->set_hp(owner, hp) ||
        !ops->get_armor_max(owner, &armor))
        return MARVEL_ARCADE_HP_INCOMPLETE;
    if (armor > 0) {
        if (!ops->set_armor_max || !ops->set_armor_hp ||
            !ops->get_armor_repair_threshold ||
            !ops->get_armor_max(owner, &armor) ||
            !ops->registered_player_count(owner, &count) ||
            !ops->set_armor_max(owner, scale_add(armor, count, 0, gain.reinforced_hp)) ||
            !ops->get_armor_max(owner, &armor) || !ops->set_armor_hp(owner, armor) ||
            !ops->get_armor_repair_threshold(owner, &threshold))
            return MARVEL_ARCADE_HP_INCOMPLETE;
        if (threshold > 0 &&
            (!ops->set_armor_repair_threshold ||
             !ops->get_armor_repair_threshold(owner, &threshold) ||
             !ops->registered_player_count(owner, &count) ||
             !ops->set_armor_repair_threshold(owner,
                 scale_add(threshold, count, 0, gain.armor_repair_damage))))
            return MARVEL_ARCADE_HP_INCOMPLETE;
    }
    return MARVEL_ARCADE_HP_APPLIED;
}

MarvelArcadeEnemyHPResult marvel_arcade_reset_hand_hp(
    const MarvelArcadeEnemyHPOps *ops, MarvelArcadeEnemyHPMode mode, MarvelMasterMoldHandHP data)
{
    if (!ops || !ops->registered_player_count || !ops->set_max_hp ||
        !ops->get_max_hp || !ops->set_hp || !ops->set_armor_max)
        return MARVEL_ARCADE_HP_UNAVAILABLE;
    void *const owner = ops->owner;
    int32_t count, hp;
    if (!ops->registered_player_count(owner, &count))
        return MARVEL_ARCADE_HP_UNAVAILABLE;
    if (!ops->set_max_hp(owner, scale_add(data.hand_hp, count, bonus_slot(mode), data.extra_player_hp)) ||
        !ops->get_max_hp(owner, &hp) || !ops->set_hp(owner, hp) ||
        !ops->registered_player_count(owner, &count) ||
        !ops->set_armor_max(owner, scale_add(data.hand_start_armor, count, 0, data.extra_player_armor)))
        return MARVEL_ARCADE_HP_INCOMPLETE;
    return MARVEL_ARCADE_HP_APPLIED;
}
