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
