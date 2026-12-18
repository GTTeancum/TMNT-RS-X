#include "bug_jump_attack.h"
#include <math.h>

bool marvel_bug_jump_attack_dispatch(const MarvelJumpAttackOps *ops,void *ctx,
                                     MarvelJumpAttackEvent ev,float dt)
{
    if (!ops || !ops->apply || !isfinite(dt) || dt<0.0f)
        return false;
    switch (ev) {
    case MARVEL_JUMP_ATTACK_ENTER:
        return ops->apply(ctx,MARVEL_JUMP_CLEAR_FLYING,0,0.0f) &&
               ops->apply(ctx,MARVEL_JUMP_BASE_ENTER,0,dt);
    case MARVEL_JUMP_ATTACK_EXIT:
        return ops->apply(ctx,MARVEL_JUMP_BASE_EXIT,0,dt);
    case MARVEL_JUMP_ATTACK_TICK:
        break;
    default:
        return false;
    }

    MarvelJumpAttackObservation a;
    if (!ops->read || !ops->read(ctx,&a))
        return false;
    if (a.current_attack && a.phase==1 && a.animator_finished) {
        if (!ops->apply(ctx,MARVEL_JUMP_SET_PHASE,2,0.0f) ||
            !ops->apply(ctx,MARVEL_JUMP_PLAY_ATTACK_CLIP,MARVEL_JUMP_LOOP,0.0f) ||
            !ops->read(ctx,&a))
            return false;
    } else if (a.current_attack && a.phase==2 && a.actual_z_speed<0.0f) {
        if (!ops->apply(ctx,MARVEL_JUMP_SET_PHASE,3,0.0f) ||
            !ops->apply(ctx,MARVEL_JUMP_PLAY_ATTACK_CLIP,MARVEL_JUMP_RECOVERY,0.0f) ||
            !ops->read(ctx,&a))
            return false;
    }
    /* Stock checks the live phase again after playing an animation;
     * descent and landing may dispatch in the same callback. */
    if (a.phase!=1 && a.on_ground && a.actual_z_speed<=0.0f) {
        if (a.land_clip_exists &&
            !ops->apply(ctx,MARVEL_JUMP_PLAY_LAND,0,1.0f))
            return false;
        /* ChangeState invokes the original exit synchronously. Do not also
         * issue a base exit manually in this update. */
        return ops->apply(ctx,MARVEL_JUMP_CHANGE_TO_IDLE_STATE,7,0.0f);
    }
    return true;
}

bool marvel_bug_jump_attack_animation(const MarvelJumpAnimationOps *ops,void *ctx,
                                       MarvelJumpAnimationMotion a)
{
    if (!ops || !ops->play_base_attack_animation || !a.ordinary_local ||
        !a.in_actual_jump_state || !a.current_attack_exists)
        return false;
    if (a.active_phase==1) {
        if (!ops->full_reset_speed || !ops->full_reset_speed(ctx))
            return false;
    } else if (a.active_phase==2) {
        if (!ops->set_speed || !ops->set_max_speed || !ops->set_acceleration ||
            (a.facing_x!=-1 && a.facing_x!=1) ||
            !isfinite(a.horizontal_impulse_speed) ||
            !isfinite(a.horizontal_impulse_deceleration) ||
            !isfinite(a.vertical_impulse_speed) || !isfinite(a.global_gravity_accel) ||
            !isfinite(a.global_gravity_max_speed))
            return false;
        if (!ops->set_speed(ctx,a.horizontal_impulse_speed*(float)a.facing_x,
                             0.0f,a.vertical_impulse_speed) ||
            !ops->set_max_speed(ctx,0.0f,0.0f,a.global_gravity_max_speed) ||
            !ops->set_acceleration(ctx,a.horizontal_impulse_deceleration,
                                     a.horizontal_impulse_deceleration,
                                     a.global_gravity_accel))
            return false;
    }
    return ops->play_base_attack_animation(ctx);
}
