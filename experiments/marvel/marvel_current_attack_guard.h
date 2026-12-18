#ifndef MARVEL_CURRENT_ATTACK_GUARD_H
#define MARVEL_CURRENT_ATTACK_GUARD_H

#include "marvel_attack_effect_facts.h"

typedef enum MarvelCurrentAttackGuardSite {
    MARVEL_ATTACK_GUARD_NOT_SELECTED,
    MARVEL_ATTACK_GUARD_VERIFIED_BASE_GRAB,
    MARVEL_ATTACK_GUARD_VERIFIED_BASE_BOXED_HURT,
    MARVEL_ATTACK_GUARD_VERIFIED_BASE_DIRECT_HURT,
    MARVEL_ATTACK_GUARD_UNBOUND_SITE
} MarvelCurrentAttackGuardSite;

typedef enum MarvelCurrentAttackGuardObservation {
    MARVEL_ATTACK_GUARD_CURRENT_UNOBSERVED,
    MARVEL_ATTACK_GUARD_CURRENT_ABSENT,
    MARVEL_ATTACK_GUARD_CURRENT_PRESENT
} MarvelCurrentAttackGuardObservation;

typedef enum MarvelCurrentAttackGuardResult {
    MARVEL_ATTACK_GUARD_IGNORED,
    MARVEL_ATTACK_GUARD_UNSUPPORTED,
    MARVEL_ATTACK_GUARD_UNAVAILABLE,
    MARVEL_ATTACK_GUARD_EFFECT_PASS,
    MARVEL_ATTACK_GUARD_EFFECT_VETO
} MarvelCurrentAttackGuardResult;

/* Answers only the current VICTIM attack's typed effect term at the
 * specified base source edge. Not global eligibility, an AttackResult,
 * or cancellation of the enclosing native grab/hit operation. No armor
 * phase/latch/cap, target HP, or attacker damage fields are consumed. */
static inline MarvelCurrentAttackGuardResult marvel_current_attack_effect_guard(
    MarvelCurrentAttackGuardSite site,MarvelCurrentAttackGuardObservation observation,
    const MarvelAttackEffectFacts *current_victim_effect)
{
    if(site==MARVEL_ATTACK_GUARD_NOT_SELECTED) return MARVEL_ATTACK_GUARD_IGNORED;
    const bool grab=site==MARVEL_ATTACK_GUARD_VERIFIED_BASE_GRAB;
    if(!grab&&site!=MARVEL_ATTACK_GUARD_VERIFIED_BASE_BOXED_HURT&&
        site!=MARVEL_ATTACK_GUARD_VERIFIED_BASE_DIRECT_HURT)
        return MARVEL_ATTACK_GUARD_UNSUPPORTED;
    if(observation==MARVEL_ATTACK_GUARD_CURRENT_ABSENT)
        return current_victim_effect?MARVEL_ATTACK_GUARD_UNAVAILABLE:MARVEL_ATTACK_GUARD_EFFECT_PASS;
    if(observation!=MARVEL_ATTACK_GUARD_CURRENT_PRESENT||!current_victim_effect)
        return MARVEL_ATTACK_GUARD_UNAVAILABLE;
    const bool veto=current_victim_effect->invincible_attack||
        (grab&&current_victim_effect->forbids_grab_by_effect);
    return veto?MARVEL_ATTACK_GUARD_EFFECT_VETO:MARVEL_ATTACK_GUARD_EFFECT_PASS;
}

#endif
