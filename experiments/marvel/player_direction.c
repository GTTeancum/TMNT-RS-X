#include "player_direction.h"
#include <math.h>

static float discrete_axis(float a)
{
    return (float)ceil((double)fabsf(a))*((float)(a>0.0f)-(float)(a<0.0f));
}

static bool action_vector(MarvelMovementBinding a,float *x,float *y)
{
    *x=0.0f; *y=0.0f;
    if (!a.present || !a.resolved_valid)
        return true;
    if (!isfinite(a.right) || !isfinite(a.left) || !isfinite(a.up) || !isfinite(a.down))
        return false;
    *x=a.right-a.left;
    *y=a.up-a.down;
    if (!isfinite(*x) || !isfinite(*y))
        return false;
    if (a.digital_action_type) {
        *x=discrete_axis(*x);
        *y=discrete_axis(*y);
    }
    return true;
}

bool marvel_player_direction(MarvelPlayerDirectionInput a,float *world_dx,float *world_dy)
{
    float ax,ay,dx,dy;
    if (!world_dx || !world_dy || !a.local_normal || a.room_exit || a.nonzero_bot_direction)
        return false;
    *world_dx=0.0f; *world_dy=0.0f;
    if (!a.has_controller || !a.has_scene || a.is_ko || a.cutscene || !a.active_hero ||
        (a.is_main_hud && a.main_hud_paused))
        return true;
    if (!action_vector(a.analog,&ax,&ay) || !action_vector(a.digital,&dx,&dy))
        return false;
    const volatile float x=ax+dx;
    const volatile float y=-(ay+dy);
    if (x==0.0f && y==0.0f)
        return true;
    const volatile float xx=x*x, yy=y*y;
    const volatile float sum=xx+yy;
    if (!isfinite(sum) || sum<=0.0f)
        return false;
    const float inv=1.0f/(float)sqrt((double)sum);
    *world_dx=x*inv;
    *world_dy=y*inv;
    return true;
}
