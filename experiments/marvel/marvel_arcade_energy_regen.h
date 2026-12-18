#ifndef MARVEL_ARCADE_ENERGY_REGEN_H
#define MARVEL_ARCADE_ENERGY_REGEN_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    void *actor; /* Actual currently addressed Player (may be the reserve). */
    bool (*hard_focus_active)(void *, bool *);   /* Arcade + live Active[5] > 0 */
    bool (*concentration_active)(void *, bool *); /* Arcade + live Active[2] > 0 */
    bool (*health_regen_enabled)(void *, bool *);
    bool (*current_hero_slot)(void *, uint64_t *);
    bool (*hero_timer_get)(void *, uint64_t, float *);
    bool (*hero_timer_set)(void *, uint64_t, float);
    bool (*character_health_regen_interval)(void *, float *);
    bool (*authored_energy_regen_interval)(void *, float *);
    bool (*character_health_regen_amount)(void *, int32_t *);
    bool (*duo_energy_regen_amount)(void *, int32_t *);
    bool (*authored_concentration_multiplier)(void *, int32_t *);
    bool (*player_energy_get)(void *, int32_t *);
    bool (*player_energy_set)(void *, int32_t);
    bool (*regen_ammo)(void *, float, uint64_t);
} MarvelArcadeEnergyRegenOps;

/* One existing Player.DoRegen call, not another Player.Tick or timer owner.
 * True means the call reached its existing Ammo tail. False means a
 * required live owner failed; effects already dispatched do not roll back. */
bool marvel_arcade_do_energy_regen(const MarvelArcadeEnergyRegenOps *, float dt);

#endif
