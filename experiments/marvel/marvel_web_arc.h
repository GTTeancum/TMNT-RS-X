#ifndef MARVEL_WEB_ARC_H
#define MARVEL_WEB_ARC_H
#include "character.h"
#include "marvel_web_entry.h"

typedef struct MarvelWebArc {
    Vec3 attached_position;
    float angle,angle_speed,angle_direction;
    float distance,distance_speed,target_distance;
} MarvelWebArc;

typedef struct MarvelWebArcStart {
    Vec3 authored_anchor_offset;
    float start_height,distance_start_speed,distance_max_speed,end_distance;
    float body_speed_factor,speed_ratio_min,speed_ratio_max,angle_start_degrees;
    float interrupt_cooldown,controller_x;
    bool facing_right,allow_lean,visible_on_screen;
} MarvelWebArcStart;
typedef struct MarvelWebArcEntryState {
    Vec3 start_position,previous_speed;
    float local_timer,cooldown,auto_input_cooldown;
    int32_t reversals;
    bool holding,hit_wall;
} MarvelWebArcEntryState;

/* Call at the shared normal/Kick entry's actual authored animation/body
 * point, after common owner/buffer actions. Use the selected attack's real
 * height/angle/end-distance values; owner retains visibility and sound. */
bool marvel_web_arc_start(MarvelWebArc *,MarvelWebArcEntryState *,Character *,
                          const MarvelWebArcStart *);

typedef struct MarvelWebArcContacts {
    bool authority,facing_right;
    float camera_x,playfield_x,playfield_z;
} MarvelWebArcContacts;
typedef enum MarvelWebArcStop {
    MARVEL_WEB_ARC_STOP_UNSUPPORTED,MARVEL_WEB_ARC_CONTINUE,MARVEL_WEB_ARC_STOP
} MarvelWebArcStop;
/* Takes the real retained collision results after the owner's clock and
 * offered Swing/Kick transitions. STOP calls the existing owner StopWebSwing. */
MarvelWebArcStop marvel_web_arc_stop_gate(MarvelWebArcEntryState *,const MarvelWebArcContacts *);

typedef struct MarvelWebArcTurn {
    bool colliding_with_playfield,can_lean,facing_right;
    float position_x,position_y,controller_x;
    float reverse_height,turn_around_x,turn_around_degrees;
} MarvelWebArcTurn;
bool marvel_web_arc_turn(MarvelWebArc *,MarvelWebArcEntryState *,const MarvelWebArcTurn *,bool *lean);

typedef struct MarvelWebArcControl {
    float selected_angle_accel_degrees,selected_angle_max_degrees;
    float distance_accel,distance_max_speed;
    /* True existing owner decisions, not inferred from a terrain sample. */
    bool leaning,collided_on_z;
    float lean_speed_multiplier,collision_z;
} MarvelWebArcControl;

typedef bool (*MarvelWebFallThrough)(void *,Character *,bool);

/* First source displacement phase: call after existing loop sound,
 * authorized attack work and freeze gate, before clocks/steering. */
bool marvel_web_arc_drive(const MarvelWebArc *,Character *,bool faces_right,float dt,
                          void *,MarvelWebFallThrough);
/* Numeric tail after native reversal/stop/input branches. Call once in the
 * unique WebSwing owner; no angle/radius state in the generic Character. */
bool marvel_web_arc_update(MarvelWebArc *,const MarvelWebArcControl *,float dt);

typedef struct MarvelWebArcExit {
    float hit_wall_speed_x,hit_wall_auto_cooldown;
    float kick_repeat_cooldown,kick_release_z,normal_cooldown,normal_release_z,deceleration;
    bool faces_right;
} MarvelWebArcExit;
typedef struct MarvelWebArcExitOps {
    void *ctx;
    bool (*current_route)(void *,const Character *,MarvelWebRoute *);
    bool (*next_route)(void *,const Character *,MarvelWebRoute *);
    bool (*play_exit_sound)(void *,Character *,bool kick);
    bool (*stop_existing_attack)(void *,Character *,bool continuing);
} MarvelWebArcExitOps;
bool marvel_web_arc_exit(Character *,MarvelWebArcEntryState *,const MarvelWebArcExit *,
                         const MarvelWebArcExitOps *);
typedef struct MarvelWebArcVisitOps {
    void *ctx;
    bool has_controller;
    bool (*current_route)(void *,const Character *,MarvelWebRoute *);
    bool (*play_loop_sound)(void *,Character *,bool kick);
    /* Return transport/adapter success; managed UpdateAttack result is ignored. */
    bool (*update_existing_attack)(void *,Character *,float dt,bool);
    bool (*facing_right)(void *,const Character *,bool *);
    bool (*should_jump)(void *,Character *,bool *);
    bool (*should_attack)(void *,Character *,bool *);
    bool (*read_contacts)(void *,const Character *,MarvelWebArcContacts *);
    bool (*stop_existing_swing)(void *,Character *);
    bool (*read_turn)(void *,const Character *,MarvelWebArcTurn *);
    bool (*read_arc_control)(void *,const Character *,bool kick,MarvelWebArcControl *);
    MarvelWebFallThrough apply_fall_through;
} MarvelWebArcVisitOps;

/* Exact product-owned Swing/Kick visit. Existing Player/Character FSM
 * invokes this in its actual state, not alongside a second actor Tick. */
bool marvel_web_arc_visit(Character *,MarvelWebArc *,MarvelWebArcEntryState *,MarvelWebEntryOwner *,
                          const MarvelWebEntrySettings *,const MarvelWebEntryOps *,
                          const MarvelWebArcVisitOps *,float dt);
#endif
