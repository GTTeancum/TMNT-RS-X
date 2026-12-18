#ifndef MARVEL_ATTACK_EFFECT_FACTS_H
#define MARVEL_ATTACK_EFFECT_FACTS_H

#include <stdbool.h>
#include <stdint.h>

/* Semantic contribution from the already-proven authored AttackStats row.
 * These are not the live armor/HP/phase state, a native enum, or a wire ABI. */
typedef struct MarvelAttackEffectFacts {
    bool gives_attack_armor;
    bool forbids_grab_by_effect; /* explicit ArmorNoGrab; invincible is separate */
    bool gives_attack_no_ko_cap;
    bool invincible_attack;
} MarvelAttackEffectFacts;

/* Only pass the AttackerEffect field of an authenticated MANAGED-source
 * AttackStats row; not LvlAttack.attackerEffect or a DamageInfo property.
 * Caller verifies source identity/class and owns the actual native dispatch.
 * Unknown values leave out untouched and do not fall back to None/Armor. */
static inline bool marvel_project_authored_attacker_effect(int32_t owned_effect,
    MarvelAttackEffectFacts *out)
{
    if(!out) return false;
    MarvelAttackEffectFacts facts={0};
    switch(owned_effect) {
    case 0: break; /* None */
    case 1: facts.gives_attack_armor=true; break; /* IsArmor */
    case 2: /* IsArmorNoGrab */
        facts.gives_attack_armor=true;
        facts.forbids_grab_by_effect=true;
        break;
    case 3: /* IsArmorNoKO */
        facts.gives_attack_armor=true;
        facts.gives_attack_no_ko_cap=true;
        break;
    case 4: facts.invincible_attack=true; break; /* IsInvincible */
    default:return false;
    }
    *out=facts;
    return true;
}

#endif
