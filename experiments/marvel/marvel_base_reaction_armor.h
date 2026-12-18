#ifndef MARVEL_BASE_REACTION_ARMOR_H
#define MARVEL_BASE_REACTION_ARMOR_H

#include "marvel_attack_effect_facts.h"

typedef enum MarvelBaseReactionArmorRoute {
    MARVEL_BASE_ARMOR_NOT_SELECTED,
    MARVEL_BASE_ARMOR_VERIFIED_CHARACTER_QUERY,
    MARVEL_BASE_ARMOR_UNBOUND_ROUTE
} MarvelBaseReactionArmorRoute;

typedef enum MarvelArmorAttackObservation {
    MARVEL_ARMOR_ATTACK_UNOBSERVED,
    MARVEL_ARMOR_ATTACK_ABSENT,
    MARVEL_ARMOR_ATTACK_PRESENT
} MarvelArmorAttackObservation;

/* One coherent snapshot of the actual base Character owner. Do not infer
 * these observations from a native subtype number or defaults.
 * Player and Recovery are already bound source predicates, not enum casts. */
typedef struct MarvelBaseReactionArmorView {
    bool is_source_player,is_attack_recovery;
    bool permanent_armor,actor_armor,actor_no_ko_armor;
    bool attack_armor_latch;
    int32_t reinforced_armor_hp;
    MarvelArmorAttackObservation current_attack;
    const MarvelAttackEffectFacts *current_effect;
} MarvelBaseReactionArmorView;

typedef enum MarvelBaseReactionArmorResult {
    MARVEL_BASE_ARMOR_OK,
    MARVEL_BASE_ARMOR_IGNORED,
    MARVEL_BASE_ARMOR_UNSUPPORTED,
    MARVEL_BASE_ARMOR_UNAVAILABLE
} MarvelBaseReactionArmorResult;

/* Only Character's base reaction armor. Do not treat the returned bool as
 * complete virtual subtype armor, a no-grab guard, an HP cap or invincibility.
 * Proof of source read hooks/phase belongs to the existing actor; caller must
 * not pass a live Enemy/Player/boss override as if base answered the whole query.
 * Output stays unchanged unless OK. */
MarvelBaseReactionArmorResult marvel_base_reaction_armor(MarvelBaseReactionArmorRoute,
    const MarvelBaseReactionArmorView *,bool *);

#endif
