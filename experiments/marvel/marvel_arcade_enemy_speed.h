#ifndef MARVEL_ARCADE_ENEMY_SPEED_H
#define MARVEL_ARCADE_ENEMY_SPEED_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    void *owner; /* Actual selected Enemy getter instance/lifetime. */
    bool (*character_base_factor)(void *, float *);
    bool (*is_in_strafe_attack)(void *, bool *);
    bool (*authored_strafe_factor)(void *, float *);
    bool (*is_arcade_mode)(void *, bool *);
    bool (*active_faster_enemies_value)(void *, int32_t *);
    bool (*authored_faster_enemies_factor)(void *, float *);
} MarvelArcadeEnemySpeedOps;

/* Exact Enemy virtual getter position, after Character slow/status base but
 * before any real derived override multiplies an additional factor. Query
 * each time original movement/animation asks, not as a persistent scale.
 * False means unavailable provider, not an assumed 1.0 or default actor. */
bool marvel_arcade_enemy_movement_factor(const MarvelArcadeEnemySpeedOps *, float *);

#endif
