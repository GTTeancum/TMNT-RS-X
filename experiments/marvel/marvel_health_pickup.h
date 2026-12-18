#ifndef MARVEL_HEALTH_PICKUP_H
#define MARVEL_HEALTH_PICKUP_H

#include <stdbool.h>
#include <stdint.h>

/* Authored typed HealthPickup and Pickup fields, not legacy Pizza data. */
typedef struct {
    int32_t heal_amount, revive_amount;
    bool apply_to_inactive, play_heal_vo;
} MarvelHealthPickup;

typedef struct {
    void *owner;
    bool (*is_dead)(void *, uint64_t actor, bool *);
    bool (*is_local_player)(void *, uint64_t actor, bool *);
    bool (*read_hp)(void *, uint64_t actor, int32_t *);
    bool (*read_max_hp)(void *, uint64_t actor, int32_t *);
    bool (*read_secondary_player)(void *, uint64_t actor, uint64_t *);
    bool (*read_swapping_player)(void *, uint64_t actor, uint64_t *);
    bool (*read_alternate_hero_slot_hp)(void *, uint64_t actor, int32_t *);
    bool (*character_heal)(void *, uint64_t actor, int32_t); /* dispatch, not positive result */
    bool (*play_native_heal_fx)(void *, uint64_t actor);
    bool (*play_revive_sound)(void *, uint64_t actor);
    bool (*play_revive_inactive_sound)(void *, uint64_t collector);
    bool (*play_heal_vo)(void *, uint64_t collector);
} MarvelHealthPickupOps;

/* Product subtype CanPickup for one actual Player; caller owns TestCanPickup. */
bool marvel_health_pickup_can(const MarvelHealthPickup *, const MarvelHealthPickupOps *,
                            uint64_t collector, bool *can_pick_up);

/* Product subtype ApplyPickupEffect at existing completion (base empty).
 * Passed secondary is the captured actor, not a newly chosen hero. Only
 * zero means the existing completion supplies no secondary. */
bool marvel_health_pickup_apply(const MarvelHealthPickup *, const MarvelHealthPickupOps *,
                              uint64_t collector, uint64_t captured_secondary);

/* Optional extra VO at existing subtype PlayPickupSounds tail, not on claim. */
bool marvel_health_pickup_sound(const MarvelHealthPickup *, const MarvelHealthPickupOps *,
                               uint64_t collector);

#endif
