#ifndef MARVEL_WEB_ARC_H
#define MARVEL_WEB_ARC_H
#include "character.h"

typedef struct MarvelWebArc {
    Vec3 attached_position;
    float angle,angle_speed,angle_direction;
    float distance,distance_speed,target_distance;
} MarvelWebArc;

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

#endif
