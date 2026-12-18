#include "camera_follow.h"

#include <limits.h>
#include <math.h>

static float clamp(float v, float a, float b)
{
    return fmaxf(a, fminf(v,b));
}

static int sign(float v)
{
    return (v > 0.0f) - (v < 0.0f);
}

static bool settings(const MarvelFollowSettings *c)
{
    return c && isfinite(c->path.start_x) && isfinite(c->path.end_x) &&
        c->path.end_x>c->path.start_x && isfinite(c->path.path_y) &&
        c->path.width==480 && c->path.height==270 && c->zoom==1.0f &&
        isfinite(c->scene_width) && isfinite(c->scene_height) &&
        c->scene_width>0 && c->scene_height>0 &&
        c->scene_offset_x==0.0f && c->scene_offset_y==0.0f &&
        isfinite(c->follow_accel) && isfinite(c->move_accel) &&
        isfinite(c->max_speed) && isfinite(c->min_move_speed) &&
        c->follow_accel>=0 && c->move_accel>=0 &&
        c->min_move_speed>=0 && c->max_speed>=c->min_move_speed;
}

static float step_axis(float now,float goal,float *speed,
                       const MarvelFollowSettings *cfg,float dt)
{
    const int toward=sign(goal-now);
    if (toward && *speed != 0.0f && sign(*speed) != toward)
        *speed=cfg->min_move_speed*(float)toward;
    *speed=clamp(*speed+((float)toward*dt)*cfg->move_accel,-cfg->max_speed,cfg->max_speed);
    now+=*speed*dt;
    const float remaining=goal-now;
    return sign(remaining)!=toward || fabsf(remaining)<=1.0f ? goal : now;
}

static float clamp_block_axis(float prev,float proposed,float view,float lo,float hi)
{
    if ((proposed<prev && proposed<lo) || (proposed>prev && proposed+view>hi))
        return prev;
    return proposed;
}

bool marvel_camera_follow_step(const MarvelFollowSettings *cfg,MarvelFollowState *s,
                               MarvelFollowInput in)
{
    float desired, d, dt, track, drag, group_x, group_y, delta, max_delta, len, new_l, new_t;
    float width, height, effective_width, effective_height;
    if (!settings(cfg) || !s || !isfinite(in.dt) || in.dt<0 ||
        !isfinite(in.scene_speed_ratio) || in.scene_speed_ratio<=0 ||
        in.local_seats!=1 || in.projection_mode!=0 || in.networked ||
        in.force_reset || in.external_lock_zone || in.follow_offsets_nonzero)
        return false;
    if (in.taken_over || in.follow_paused || in.dt == 0.0f)
        return true; /* Scope excludes separate ForceReset / external LockedZone branch. */
    if (in.eligible_targets!=1 || !in.target_eligible || !isfinite(s->left) || !isfinite(s->top) ||
        !isfinite(s->path_ratio) || !isfinite(s->drag_ratio) ||
        !isfinite(s->path_speed) || !isfinite(s->move_x) || !isfinite(s->move_y))
        return false;
    if (in.owns_block && (!isfinite(in.owned_geometry.path_min) ||
        !isfinite(in.owned_geometry.path_max) ||
        in.owned_geometry.path_min<0.0f || in.owned_geometry.path_max>1.0f ||
        in.owned_geometry.path_min>in.owned_geometry.path_max ||
        !isfinite(in.zone_left) || !isfinite(in.zone_top) ||
        !isfinite(in.zone_right) || !isfinite(in.zone_bottom) ||
        in.zone_left>=in.zone_right || in.zone_top>=in.zone_bottom))
        return false;
    group_x=in.has_follow_override?in.follow_x:in.actor_x;
    group_y=in.has_follow_override?in.follow_y:in.actor_y;
    if (in.body_present) {
        group_x+=in.body_center_x;
        group_y+=in.body_center_y;
        if (in.scene_3d)
            group_y-=in.floor_height_ignoring_pits;
    }
    if (!isfinite(group_x) || !isfinite(group_y))
        return false;
    dt=in.dt/in.scene_speed_ratio;
    width=(float)cfg->path.width/cfg->zoom;
    height=(float)cfg->path.height/cfg->zoom;
    effective_width=width-2.0f*cfg->scene_offset_x;
    effective_height=height-2.0f*cfg->scene_offset_y;
    len=cfg->path.end_x-cfg->path.start_x;
    if (!isfinite(dt) || !isfinite(len) || !isfinite(width) || !isfinite(height))
        return false;
    /* On the only measured horizontal segment, LineDrag's normal removes Y,
     * leaving signed horizontal target offset from its last path reference. */
    track=clamp(s->drag_ratio<0.0f?s->path_ratio:s->drag_ratio,0.0f,1.0f);
    drag=group_x-(cfg->path.start_x+track*len);
    desired=drag==0.0f?s->path_ratio:clamp(s->path_ratio+drag/len,0.0f,1.0f);
    if (in.owns_block)
        desired=clamp(desired,in.owned_geometry.path_min,in.owned_geometry.path_max);
    d=desired-s->path_ratio;
    s->path_speed=clamp(s->path_speed+(d!=0.0f?1.0f:-1.0f)*cfg->follow_accel*dt,
                        0.0f,cfg->max_speed);
    max_delta=fabsf(s->path_speed*dt);
    delta=clamp(d*len,-max_delta,max_delta)/len;
    s->path_ratio=in.owns_block?s->path_ratio+delta:fmaxf(s->path_ratio,s->path_ratio+delta);
    s->drag_ratio=s->path_ratio;
    s->group_x=group_x;
    s->group_y=group_y;
    s->dest_left=cfg->path.start_x+clamp(s->path_ratio,0.0f,1.0f)*len-width*.5f;
    s->dest_top=cfg->path.path_y-height*.5f;
    new_l=step_axis(s->left,s->dest_left,&s->move_x,cfg,dt);
    new_t=step_axis(s->top,s->dest_top,&s->move_y,cfg,dt);
    if (in.owns_block) {
        new_l=clamp_block_axis(s->left,new_l,effective_width,in.zone_left,in.zone_right);
        new_t=clamp_block_axis(s->top,new_t,effective_height,in.zone_top,in.zone_bottom);
    }
    s->left=clamp(new_l,0.0f,fmaxf(0.0f,cfg->scene_width-effective_width));
    s->top=clamp(new_t,0.0f,fmaxf(0.0f,cfg->scene_height-effective_height));
    return true;
}

static bool view_int(float v)
{
    return isfinite(v) && (double)v >= INT_MIN && (double)v <= INT_MAX;
}

bool marvel_camera_follow_view(const MarvelFollowSettings *cfg,const MarvelFollowState *s,
                               MarvelFollowView *out)
{
    float w,h;
    if (!settings(cfg) || !s || !out || !view_int(s->left) || !view_int(s->top) ||
        !isfinite(cfg->collision_bottom_fraction) || cfg->collision_bottom_fraction<0 ||
        cfg->collision_bottom_fraction>1)
        return false;
    w=(float)cfg->path.width/cfg->zoom;
    h=(float)cfg->path.height/cfg->zoom;
    if (!view_int(w)||!view_int(h))
        return false;
    out->center_x=s->left+w*.5f; out->center_y=s->top+h*.5f;
    out->left=(int)s->left; out->top=(int)s->top;
    out->width=(int)w; out->height=(int)h;
    out->collision_height=(int)((float)out->height*cfg->collision_bottom_fraction);
    if ((int64_t)out->top+out->height-out->collision_height>INT_MAX)
        return false;
    out->collision_top=(int)((int64_t)out->top+out->height-out->collision_height);
    return true;
}
