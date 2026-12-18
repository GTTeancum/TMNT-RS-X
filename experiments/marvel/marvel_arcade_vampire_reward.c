#include "marvel_arcade_vampire_reward.h"

#include <limits.h>

static MarvelVampireRewardResult dispatch(
    const MarvelVampireRewardRouteOps *ops, uint64_t source, uint64_t recipient,
    MarvelVampireRewardCause cause)
{
    if (!recipient)
        return MARVEL_VAMPIRE_REWARD_NO_ACTION;
    if (!ops || !ops->send_local_targeted || !source)
        return MARVEL_VAMPIRE_REWARD_UNAVAILABLE;
    return ops->send_local_targeted(ops->owner, source, recipient, cause)
        ? MARVEL_VAMPIRE_REWARD_LOCAL_DISPATCHED : MARVEL_VAMPIRE_REWARD_INCOMPLETE;
}

MarvelVampireRewardResult marvel_arcade_route_vampire_boss_hit(
    const MarvelVampireRewardRouteOps *ops, bool arcade, int32_t active_vampire,
    uint64_t source, bool authority, uint64_t result, bool did_damage)
{
    if (!authority || !did_damage || !arcade || active_vampire <= 0)
        return MARVEL_VAMPIRE_REWARD_NO_ACTION;
    uint64_t instigator;
    bool projectile;
    if (!source || !result || !ops || !ops->attack_result_instigator ||
        !ops->attack_result_instigator(ops->owner, result, &instigator, &projectile))
        return MARVEL_VAMPIRE_REWARD_UNAVAILABLE;
    if (projectile) {
        uint64_t owner;
        if (!instigator || !ops->get_projectile_owner ||
            !ops->get_projectile_owner(ops->owner, instigator, &owner))
            return MARVEL_VAMPIRE_REWARD_UNAVAILABLE;
        instigator = owner;
    }
    return dispatch(ops, source, instigator, MARVEL_VAMPIRE_REWARD_BOSS_HIT);
}

MarvelVampireRewardResult marvel_arcade_route_vampire_enemy_ko(
    const MarvelVampireRewardRouteOps *ops, bool arcade, int32_t active_vampire,
    uint64_t source, uint64_t credited_player)
{
    if (!arcade || active_vampire <= 0)
        return MARVEL_VAMPIRE_REWARD_NO_ACTION;
    return dispatch(ops, source, credited_player, MARVEL_VAMPIRE_REWARD_ENEMY_KO);
}

static int32_t from_twos_complement(uint32_t word)
{
    if (word <= INT32_MAX)
        return (int32_t)word;
    return -1 - (int32_t)(UINT32_MAX - word);
}

MarvelVampireRewardResult marvel_arcade_apply_vampire_reward(
    const MarvelVampireRewardHealthOps *ops, bool arcade, int32_t active_vampire,
    uint64_t player, int32_t value, MarvelVampireRewardSettings settings)
{
    if (!arcade || active_vampire <= 0)
        return MARVEL_VAMPIRE_REWARD_NO_ACTION;
    uint64_t health;
    int32_t max_hp, hp;
    if (!ops || !player || !ops->get_retained_damage_taker_health ||
        !ops->get_max_hp || !ops->get_hp || !ops->set_hp ||
        !ops->get_retained_damage_taker_health(ops->owner, player, &health) || !health ||
        !ops->get_max_hp(ops->owner, health, &max_hp) ||
        !ops->get_hp(ops->owner, health, &hp))
        return MARVEL_VAMPIRE_REWARD_UNAVAILABLE;

    const int32_t amount = value > 0 ? settings.boss_hit_hp : settings.enemy_defeat_hp;
    const int32_t room = from_twos_complement((uint32_t)max_hp - (uint32_t)hp);
    const int32_t applied = room < amount ? room : amount;
    if (!ops->get_hp(ops->owner, health, &hp))
        return MARVEL_VAMPIRE_REWARD_UNAVAILABLE;
    const int32_t next = from_twos_complement((uint32_t)hp + (uint32_t)applied);
    return ops->set_hp(ops->owner, health, next)
        ? MARVEL_VAMPIRE_REWARD_HP_SET : MARVEL_VAMPIRE_REWARD_INCOMPLETE;
}
