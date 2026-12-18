#ifndef MARVEL_STOCK_DISPLACEMENT_H
#define MARVEL_STOCK_DISPLACEMENT_H
#include "solo_body_contact.h"
#include <stdint.h>

typedef struct MarvelStockDisplacement {
    float factor;
    MarvelRingPoint acceleration_factor,max_speed_factor;
    MarvelRingPoint previous_gravity_accel_factor,previous_gravity_max_factor;
    MarvelRingPoint playfield_passive_speed;
    bool gravity_modified,playfield_passive_enabled;
    bool inside_pit,was_inside_pit,invalid_quadrant;
    uintptr_t pushed_against;
    int32_t quadrant_x,quadrant_y;
} MarvelStockDisplacement;

void marvel_stock_reset_speed(MarvelSoloBody *,MarvelStockDisplacement *);
void marvel_stock_reset_gravity(MarvelStockDisplacement *);
void marvel_stock_apply_gravity(MarvelStockDisplacement *,bool owner_allows,
                                 MarvelRingPoint acceleration_factor,MarvelRingPoint max_speed_factor);

/* Exact native RigidBody.Position and lazy Quadrant cache. The camera and
 * terrain adapters may write the body directly, but must mark the same cache
 * via note_position at their respective native Position setters. */
void marvel_stock_rigid_body_note_position(MarvelStockDisplacement *,MarvelRingPoint old_position,
                                           MarvelRingPoint new_position);
bool marvel_stock_rigid_body_set_position(MarvelSoloBody *,MarvelStockDisplacement *,MarvelRingPoint);
bool marvel_stock_rigid_body_get_quadrant(const MarvelSoloBody *,MarvelStockDisplacement *,int out_xy[2]);

/* Stock local RigidBody.Tick, including its own snapshot and passive speed.
 * Use once in the all-body phase; do not also call marvel_body_snapshot or
 * a diagnostic integration step around it. No linked-body or net prediction. */
bool marvel_stock_rigid_body_tick(MarvelSoloBody *,MarvelStockDisplacement *,float dt);
#endif
