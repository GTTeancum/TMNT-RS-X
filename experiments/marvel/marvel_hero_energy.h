#ifndef MARVEL_HERO_ENERGY_H
#define MARVEL_HERO_ENERGY_H

#include "marvel_fixed_hero_slot.h"

/* Marvel product resource policy on the fixed runtime slot. No actor state,
 * save format, animation, team-special message scheduling or NinjaPower. */
typedef struct MarvelHeroEnergyOps {
    void *ctx;
    bool (*read_authority)(void *,MarvelHeroIdentity actor,bool *);
    bool (*read_spawn_dropping)(void *,MarvelHeroIdentity actor,bool *);
    bool (*old_school_specials)(void *,bool *enabled,int32_t *health_cost);
    bool (*infinite_energy)(void *,MarvelHeroIdentity actor,bool *);
    bool (*read_native_hp)(void *,MarvelHeroSlotRef,int32_t *);
    bool (*read_energy)(void *,MarvelHeroSlotRef,int32_t *energy,float *energy_cost_scale);
    /* Writes use the existing sole owner and its native setter behavior.
     * OldSchool uses raw HeroInfo HP bounds [0,MaxHP], not Character.Hurt
     * and not PlayerHealthStat's prologue-effective floor. */
    bool (*write_raw_slot_hp)(void *,MarvelHeroSlotRef,int32_t);
    bool (*write_energy)(void *,MarvelHeroSlotRef,int32_t);
    /* Empty/bar feedback uses actual CharacterInfo/sound and controller
     * when available; caller's native dispatcher handles local #40. */
    bool (*depleted_sound_if_not_playing)(void *,MarvelHeroIdentity actor);
    bool (*depleted_rumble_if_controller)(void *,MarvelHeroIdentity actor,float left,float right);
    bool (*broadcast_depleted_40)(void *,MarvelHeroIdentity seat);
    /* Actual typed actor-owned _specialAttack reference; 0 is null.
     * Resolve its cost only after TryStartAttack authority/drop checks. */
    bool (*read_native_special)(void *,MarvelHeroIdentity actor,MarvelHeroIdentity *attack);
    bool (*read_authored_special_cost)(void *,MarvelHeroIdentity attack,int32_t *cost);
    bool (*read_team_help_team_special_cost)(void *,MarvelHeroIdentity reserve,int32_t *cost);
} MarvelHeroEnergyOps;

bool marvel_hero_energy_has_required(const MarvelHeroEnergyOps *,const MarvelFixedHeroBinding *,
                                     int32_t authored_cost,bool power,bool *has_energy);
bool marvel_hero_energy_try_consume(const MarvelHeroEnergyOps *,const MarvelFixedHeroBinding *,
                                    int32_t authored_cost,bool power,bool *spent_or_infinite);
/* Resource boundary for StartSpecial only. Existing owner decides when to
 * call, then emits #87/bonus/FSM if accepted, not the other way around. */
bool marvel_hero_energy_charge_special(const MarvelHeroEnergyOps *,const MarvelFixedHeroBinding *,bool *accepted);
/* Same-seat TeamHelp reason6 preflight only: ordinary initiator special row
 * then the reserve's TeamHelpTeamSpecialAction authored cost. Does not
 * consume the special buffer, queue a Team Special, or debit either actor. */
bool marvel_hero_energy_team_special_preflight(const MarvelHeroEnergyOps *,const MarvelFixedHeroBinding *initiator,
    const MarvelFixedHeroBinding *reserve,bool *affordable);

#endif
