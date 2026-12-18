#ifndef MARVEL_COOKED_GAMEPLAY_RULES_H
#define MARVEL_COOKED_GAMEPLAY_RULES_H
#include "cooked_game_settings.h"
#include "cooked_attack_list.h"
#include "stock_generate_damage.h"
#include "stock_effective_damage.h"

typedef struct MarvelCookedRules {
    MarvelCookedStage01Globals globals;
    MarvelCookedDamageType *damage;
    MarvelCookedKnockdownType *knockdowns;
    size_t damage_capacity,knockdown_capacity,damage_count,knockdown_count;
    bool loaded;
} MarvelCookedRules;

typedef struct MarvelCookedBoundAttack {
    MarvelStockAttackDamageInput input;
    MarvelStockDamageTypeInput type;
    MarvelStockKnockdownInput knockdown;
    bool has_knockdown;
} MarvelCookedBoundAttack;

/* Takes caller-owned array storage and content buffer. No authored values
 * are copied into the repository; readers retain real linked records. */
bool marvel_cooked_rules_load(MarvelCookedRules *,MarvelCookedBytes,MarvelCookedGameSettingsIssue *);
const MarvelCookedDamageType *marvel_cooked_damage_named(const MarvelCookedRules *,MarvelCookedBytes);
const MarvelCookedKnockdownType *marvel_cooked_knockdown_named(const MarvelCookedRules *,MarvelCookedBytes);

bool marvel_cooked_bind_direct_melee(const MarvelCookedRules *,const MarvelCookedAttackRow *,
                                    const void *actual_owner,MarvelStockDamageOwnerKind,
                                    bool owner_is_iplayer,MarvelCookedBoundAttack *);
bool marvel_cooked_damage_numbers(const MarvelCookedRules *,const MarvelStockGeneratedDamage *,
    unsigned difficulty,MarvelStockDamageNumbers live_observations,MarvelStockDamageNumbers *out);
#endif
