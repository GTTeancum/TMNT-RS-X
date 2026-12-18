#ifndef MARVEL_ENEMY_GROUND_CLOCK_H
#define MARVEL_ENEMY_GROUND_CLOCK_H

#include <stdbool.h>

typedef enum MarvelEnemyGroundClockResult {
    MARVEL_ENEMY_GROUND_CLOCK_UNAVAILABLE,
    MARVEL_ENEMY_GROUND_CLOCK_UNCHANGED,
    MARVEL_ENEMY_GROUND_CLOCK_UPDATED
} MarvelEnemyGroundClockResult;

typedef struct MarvelEnemyGroundClockOps {
    void *ctx;
    /* Authentication includes initial retained Character/body ownership,
     * the correct Character.Tick pre-components edge, and actual existing
     * timeOffGround field (not an observer counter). */
    bool (*owns_tick)(void *,const void *actor,const float *existing_clock);
    bool (*has_body)(void *,const void *actor,bool *);
    bool (*displacement_enabled)(void *,const void *actor,bool *);
    bool (*has_scene)(void *,const void *actor,bool *);
    bool (*is_3d)(void *,const void *actor,bool *);
    bool (*playfield_correction_yz)(void *,const void *actor,float *axis_y,float *axis_z);
    bool (*fall_thru)(void *,const void *actor,bool *);
    bool (*going_towards_floor)(void *,const void *actor,bool *);
} MarvelEnemyGroundClockOps;

/* Exact source-owned UpdateGroundDetection branch replacing one existing
 * clock write, never appended after that write. It does not run physics,
 * move a body, force a grounded query result or call Tick. UNAVAILABLE
 * leaves clock untouched and must not imply eligibility/fallback. */
MarvelEnemyGroundClockResult marvel_enemy_ground_clock_update(
    const MarvelEnemyGroundClockOps *,const void *actor,float *existing_clock,float dt);

#endif
