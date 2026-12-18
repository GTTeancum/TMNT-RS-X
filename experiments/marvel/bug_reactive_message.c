#include "bug_reactive_message.h"
#include <math.h>

bool marvel_bug_on_player_attack(const MarvelBugReactiveOps *o,void *ctx,
                                 MarvelGameRng *rng,MarvelBugPlayerAttackMessage a)
{
    if (!o || !rng || rng->next>624 || !a.normal_opening_melee ||
        !o->clear_previous_projectile_flag || !isfinite(a.actual_block_incoming_chance))
        return false;
    /* Local source states: Roaming5, Idle7, Seeking8. Ignore other
     * messages before even touching the prior projected attack flag. */
    if (!a.sender_is_current_target ||
        (a.enemy_state!=5 && a.enemy_state!=7 && a.enemy_state!=8))
        return true;
    if (!a.damage_type_resolved ||
        (!a.damage_type_can_block && !a.block_even_if_unblockable))
        return o->clear_previous_projectile_flag(ctx);
    /* Exactly one draw even when CanBlock is about to reject, or the
     * sender is too far away; stock uses the shared global stream. */
    const double r=marvel_game_rng_sample(rng);
    if (r<(double)a.actual_block_incoming_chance) {
        if (!o->can_block) return false;
        if (o->can_block(ctx)) {
            float bx,by,sx,sy;
            if (!o->read_projected_points ||
                !o->read_projected_points(ctx,&bx,&by,&sx,&sy))
                return false;
            const float dx=bx-sx,dy=by-sy;
            const volatile float xx=dx*dx,yy=dy*dy;
            const float len=(float)sqrt((double)(xx+yy));
            if (len<(float)a.actual_preventive_max_distance) {
                if (!o->face_sender || !o->change_to_live_block_state ||
                    !o->send_self_event103_with_sender || !o->face_sender(ctx) ||
                    !o->change_to_live_block_state(ctx) ||
                    !o->send_self_event103_with_sender(ctx))
                    return false;
            }
        }
    }
    return o->clear_previous_projectile_flag(ctx);
}
