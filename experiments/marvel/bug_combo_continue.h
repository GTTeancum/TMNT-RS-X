#ifndef MARVEL_BUG_COMBO_CONTINUE_H
#define MARVEL_BUG_COMBO_CONTINUE_H
#include <stdbool.h>

typedef struct MarvelBugComboSample {
    bool actual_target, has_required_slot, keep_speed_for_combo;
    float actor_world_x, actor_world_y, target_world_x, target_world_y;
    float actor_position2d_x, actor_position2d_y;
    float slot_projected_x, slot_projected_y;
    float next_attack_depth_min, next_attack_depth_max, extra_lunge_reach;
} MarvelBugComboSample;

typedef enum MarvelBugComboGate {
    MARVEL_COMBO_UNSUPPORTED, MARVEL_COMBO_END, MARVEL_COMBO_CONTINUE,
    MARVEL_COMBO_LUNGE
} MarvelBugComboGate;

typedef struct MarvelBugLungeInput {
    float actual_speed_y, actual_speed_z, gravity_accel, gravity_max_speed;
    float shared_lunge_speed;
    int horizontal_facing;
} MarvelBugLungeInput;

typedef struct MarvelBugLunge {
    float shared_lunge_accel;
    float speed_x,speed_y,speed_z;
    float accel_x,accel_y,accel_z;
    float max_x,max_y,max_z;
} MarvelBugLunge;

/* Ordinary authored three-step Bug melee combo. Caller has the selected
 * attack and runs actual FinishAttack clock/phase/token transitions. This
 * seam starts at the geometric decision for another authored step. */
MarvelBugComboGate marvel_bug_combo_geometry(MarvelBugComboSample a);
bool marvel_bug_combo_lunge(MarvelBugLungeInput a,MarvelBugLunge *result);
#endif
