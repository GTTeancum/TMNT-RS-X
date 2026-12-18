#ifndef MARVEL_ARCADE_VAMPIRE_REWARD_H
#define MARVEL_ARCADE_VAMPIRE_REWARD_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    MARVEL_VAMPIRE_REWARD_ENEMY_KO,
    MARVEL_VAMPIRE_REWARD_BOSS_HIT
} MarvelVampireRewardCause;

typedef enum {
    MARVEL_VAMPIRE_REWARD_NO_ACTION = 0,
    MARVEL_VAMPIRE_REWARD_LOCAL_DISPATCHED,
    MARVEL_VAMPIRE_REWARD_HP_SET,
    MARVEL_VAMPIRE_REWARD_UNAVAILABLE,
    MARVEL_VAMPIRE_REWARD_INCOMPLETE
} MarvelVampireRewardResult;

typedef struct {
    void *owner;
    bool (*attack_result_instigator)(void *, uint64_t result, uint64_t *, bool *is_projectile);
    bool (*get_projectile_owner)(void *, uint64_t projectile, uint64_t *);
    /* Existing symbolic local direct event: no packet, broadcast, focus or
     * active-hero retarget. Real recipient/initialization checks still apply. */
    bool (*send_local_targeted)(void *, uint64_t source, uint64_t recipient,
                                MarvelVampireRewardCause);
} MarvelVampireRewardRouteOps;

/* Reached actual Boss/Hand post-result continuation only. Boss HP update
 * setup already ran. did_damage is actual virtual result semantics, not a
 * reconstructed HP delta. */
MarvelVampireRewardResult marvel_arcade_route_vampire_boss_hit(
    const MarvelVampireRewardRouteOps *, bool arcade, int32_t active_vampire,
    uint64_t source, bool has_authority, uint64_t attack_result, bool did_damage);

/* Inside reached actual Enemy.RewardPlayerKO grant, after taking the real
 * instigator latch and its shared counter/sound updates. Caller owns
 * lethal transition/damage-owner resolution and proper deduplication. */
MarvelVampireRewardResult marvel_arcade_route_vampire_enemy_ko(
    const MarvelVampireRewardRouteOps *, bool arcade, int32_t active_vampire,
    uint64_t source, uint64_t credited_player);

typedef struct {
    int32_t boss_hit_hp, enemy_defeat_hp;
} MarvelVampireRewardSettings;

typedef struct {
    void *owner;
    bool (*get_retained_damage_taker_health)(void *, uint64_t addressed_actor,
                                             uint64_t *health);
    bool (*get_max_hp)(void *, uint64_t health, int32_t *);
    bool (*get_hp)(void *, uint64_t health, int32_t *);
    bool (*set_hp)(void *, uint64_t health, int32_t);
} MarvelVampireRewardHealthOps;

/* After Character's base ProcessMessage on the addressed actor and only for
 * the actual delivered typed VampireHeal. Payload value >0 selects boss-hit,
 * otherwise enemy defeat. Pass fresh ActiveProfile/mode evidence. */
MarvelVampireRewardResult marvel_arcade_apply_vampire_reward(
    const MarvelVampireRewardHealthOps *, bool arcade, int32_t active_vampire,
    uint64_t addressed_player, int32_t value, MarvelVampireRewardSettings);

#endif
