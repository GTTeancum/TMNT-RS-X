#include "player_ground_move.h"
#include <math.h>

static int sign(float x){return (x>0.0f)-(x<0.0f);}

bool marvel_player_ground_move(MarvelPlayerMoveObservation o,MarvelPlayerGroundMoveCmd *c)
{
    if (!c || !o.grounded || o.flying || !isfinite(o.actual_x) ||
        !isfinite(o.world_y) || !isfinite(o.world_z) ||
        !isfinite(o.input_x) || !isfinite(o.input_y) ||
        !isfinite(o.walk_speed) || !isfinite(o.walk_accel) || !isfinite(o.run_accel) ||
        !isfinite(o.current_cap_z) || !isfinite(o.current_accel_z) || !isfinite(o.gravity_cap))
        return false;
    const float accel=o.sprinting?o.run_accel:o.walk_accel;
    const float x=(o.has_control&&o.allow_input)?o.input_x:0.0f;
    const float y=(o.has_control&&o.allow_input)?o.input_y:0.0f;
    *c=(MarvelPlayerGroundMoveCmd){.accel_x=accel,.accel_y=accel,.accel_z=o.current_accel_z};
    if (x==0.0f && y==0.0f) {
        c->write_caps=o.zero_input_updates_gravity_cap;
        c->cap_z=o.gravity_cap;
        return true;
    }
    c->has_motion_input=true;
    if (x!=0.0f) {
        const bool left=x<0.0f;
        c->update_last_flip=true;
        c->face_left=left;
        if (left!=o.facing_left && o.idle_animation) {
            c->turn=MARVEL_PLAYER_MOVE_TURN_ANIMATION;
            c->face_target_x=o.actual_x+x;
            c->face_target_y=o.world_y;
            c->face_target_z=o.world_z;
        } else if (!o.turn_in_progress) {
            c->turn=MARVEL_PLAYER_MOVE_FACE_IMMEDIATE;
        }
    }
    c->write_caps=true;
    c->refresh_z_cap_after_turn=c->turn!=MARVEL_PLAYER_MOVE_KEEP_FACING;
    c->cap_x=x*o.walk_speed;
    c->cap_y=y*o.walk_speed;
    c->cap_z=o.current_cap_z;
    c->reverse_after_caps=true;
    return true;
}

bool marvel_player_reverse(float cap_x,float cap_y,float factor,float *vx,float *vy)
{
    if (!vx || !vy || !isfinite(*vx) || !isfinite(*vy) ||
        !isfinite(cap_x) || !isfinite(cap_y) || !isfinite(factor))
        return false;
    if (*vx!=0.0f && sign(*vx)!=sign(cap_x))
        *vx*=-factor;
    else if (*vy!=0.0f && sign(*vy)!=sign(cap_y))
        *vy*=-factor;
    return true;
}
