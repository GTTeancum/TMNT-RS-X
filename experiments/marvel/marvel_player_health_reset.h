#ifndef MARVEL_PLAYER_HEALTH_RESET_H
#define MARVEL_PLAYER_HEALTH_RESET_H

#include "marvel_fixed_hero_slot.h"

typedef uint64_t MarvelHealthStatIdentity;

typedef struct {
    void *ctx;
    /* The retained DamageTaker.HealthStat equivalent, not the actor's
       now-cleared PlayerInfo or newly selected HeroInfo. Both a real initial
       default stat and a retained fixed-slot adapter are valid owners. */
    bool (*get_attached_health_stat)(void *, MarvelHeroIdentity actor, MarvelHealthStatIdentity *);
    /* Actual virtual MinHP setter on that owner. PlayerHealthStat sets its own
       nonnegative minimum, then reclamps existing HP through its fixed HeroInfo. */
    bool (*set_min_hp)(void *, MarvelHealthStatIdentity owner, int32_t minimum);
} MarvelPlayerHealthResetOps;

/* Replaces only the HP/minimum part of native charReset, solely for the
   product's ordinary Marvel Player (virtual ResetHPOnReset=false).
   Does not detach/replace the health-stat owner, write full HP, or continue
   shared reset on a missing/unavailable provider. */
bool marvel_reset_player_health(const MarvelPlayerHealthResetOps *, MarvelHeroIdentity actor);

#endif
