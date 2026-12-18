#ifndef MARVEL_ENEMY_FLIGHT_PREP_H
#define MARVEL_ENEMY_FLIGHT_PREP_H

#include "cooked_stage01_roles.h"

/* Source-only preparation view of an actual accepted Enemy base row.
 * No runtime wire layout. AnimationID payload slices borrow the input
 * buffer; use the existing typed animation resolver, never name inference. */
typedef struct MarvelEnemyFlightPrep {
    bool is_flying_type, start_flying, can_switch_flying_to_target;
    bool fly_limited_by_camblock_settings;
    float switch_delay_initial[2], switch_delay[2], recover_delay[2];
    MarvelCookedBytes idle_anim_flying, run_anim_flying, block_anim_flying;
} MarvelEnemyFlightPrep;

/* Supply exact typed row and cursor after its GameObject2d prefix.
 * Original complete bounded row must parse to EOF. Outer loader still
 * owns typed scene-region and physical actor/template provenance.
 * Output and cursor untouched on failure; never creates an actor. */
bool marvel_enemy_flight_project(const MarvelCookedObjectPrefix *,
    MarvelCookedReader *bounded_row,MarvelEnemyFlightPrep *);

#endif
