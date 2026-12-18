#ifndef MARVEL_EFFECTIVE_DAMAGE_PROVIDER_H
#define MARVEL_EFFECTIVE_DAMAGE_PROVIDER_H

#include <stdbool.h>
#include <stdint.h>
#include "stock_effective_damage.h"

typedef enum MarvelEffectiveDamageRoute {
    MARVEL_EFFECTIVE_NOT_SELECTED,
    /* Positively bound live typed hit and comparison to the owned
     * GameInfo/GameSettings and actor schema; not full hit-route parity. */
    MARVEL_EFFECTIVE_VERIFIED_TYPED,
    MARVEL_EFFECTIVE_UNBOUND
} MarvelEffectiveDamageRoute;

typedef enum MarvelEffectiveVictim {
    MARVEL_EFFECTIVE_VICTIM_UNKNOWN,
    MARVEL_EFFECTIVE_VICTIM_OTHER_CHARACTER,
    MARVEL_EFFECTIVE_VICTIM_PLAYER,
    MARVEL_EFFECTIVE_VICTIM_ENEMY
} MarvelEffectiveVictim;

typedef enum MarvelEffectiveProviderResult {
    MARVEL_EFFECTIVE_PROVIDER_OK,
    MARVEL_EFFECTIVE_PROVIDER_IGNORED,
    MARVEL_EFFECTIVE_PROVIDER_UNAVAILABLE,
    MARVEL_EFFECTIVE_PROVIDER_UNSUPPORTED,
    MARVEL_EFFECTIVE_PROVIDER_READ_ERROR
} MarvelEffectiveProviderResult;

typedef struct MarvelEffectiveHitView {
    float damage,player_override;
    bool has_player_override;
    const void *effective_type; /* actual generated/cloned instance type */
    const void *raw_owner;      /* actual DamageInfo.Owner, can be null */
} MarvelEffectiveHitView;

/* Selected authored scalar view only, not a copied game settings owner.
 * Snapshot reads must not assign defaults, mutate any game state or
 * reevaluate under a different GameInfo instance. */
typedef struct MarvelEffectiveSettingsView {
    float easy,normal,hard;
    float critical,resist;
} MarvelEffectiveSettingsView;

typedef struct MarvelEffectiveDamageOps {
    void *ctx;
    bool (*read_live_hit)(void *,const void *typed_damage,MarvelEffectiveHitView *);
    bool (*classify_victim)(void *,const void *victim,MarvelEffectiveVictim *);
    bool (*read_type_elemental)(void *,const void *actual_effective_type,uint32_t *);
    bool (*read_enemy_masks)(void *,const void *victim,uint32_t *weakness,uint32_t *resistance);
    bool (*read_enemy_staggered)(void *,const void *victim,bool *);
    bool (*read_authored_settings)(void *,MarvelEffectiveSettingsView *);
    bool (*read_difficulty)(void *,int32_t *);
    /* Only inspect raw owner's own source type; for actual Player, read
     * its live team-up bonus. Do not traverse projectile or credit owners. */
    bool (*read_raw_owner_player_bonus)(void *,const void *raw_owner,bool *is_player,bool *has_bonus);
} MarvelEffectiveDamageOps;

/* Call at the actual shared GetEffectiveDamage observation site, each time
 * with the current damage object: original, residual, or genuine capped clone.
 * No route/counter/shield reaction/hold admission is enabled by this query.
 * Result is unchanged unless the provider returns OK. */
MarvelEffectiveProviderResult marvel_read_effective_damage(MarvelEffectiveDamageRoute,
    const void *typed_damage,const void *registered_victim,const MarvelEffectiveDamageOps *,
    MarvelStockEffectiveDamage *);

#endif
