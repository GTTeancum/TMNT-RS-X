#ifndef MARVEL_PLAYER_GROUND_MOVE_H
#define MARVEL_PLAYER_GROUND_MOVE_H
#include <stdbool.h>

typedef struct MarvelPlayerMoveObservation {
    float actual_x, world_y,world_z;
    float input_x,input_y;
    float walk_speed,walk_accel,run_accel;
    float current_cap_z,current_accel_z,gravity_cap;
    bool grounded,sprinting,flying,has_control,allow_input;
    bool facing_left,idle_animation,turn_in_progress,zero_input_updates_gravity_cap;
} MarvelPlayerMoveObservation;

typedef enum MarvelPlayerMoveTurn {
    MARVEL_PLAYER_MOVE_KEEP_FACING,
    MARVEL_PLAYER_MOVE_FACE_IMMEDIATE,
    MARVEL_PLAYER_MOVE_TURN_ANIMATION
} MarvelPlayerMoveTurn;

typedef struct MarvelPlayerGroundMoveCmd {
    float accel_x,accel_y,accel_z;
    bool has_motion_input,write_caps,refresh_z_cap_after_turn;
    float cap_x,cap_y,cap_z;
    bool update_last_flip,face_left;
    float face_target_x,face_target_y,face_target_z;
    MarvelPlayerMoveTurn turn;
    bool reverse_after_caps;
} MarvelPlayerGroundMoveCmd;

/* Normal grounded non-flying branch. Input is real GetDirection output.
 * Apply turn/facing commands before reading subsequent cap.z and calling
 * the separate reversal helper on actual post-write displacement. */
bool marvel_player_ground_move(MarvelPlayerMoveObservation o,MarvelPlayerGroundMoveCmd *out);

/* Source changes only the first reversing component: X, else Y.
 * output speed has untouched Z. Returns false on unsupported nonfinite data. */
bool marvel_player_reverse(float cap_x,float cap_y,float factor,float *speed_x,float *speed_y);
#endif
