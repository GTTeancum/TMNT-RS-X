#include "bug_combo_continue.h"
#include <math.h>

static bool includes(float lo,float hi,float p)
{
    return p>=lo && p<=hi;
}

MarvelBugComboGate marvel_bug_combo_geometry(MarvelBugComboSample a)
{
    if (!a.has_required_slot)
        return MARVEL_COMBO_END;
    /* A resolved live target is a precondition at this source seam. */
    if (!a.actual_target || !isfinite(a.actor_world_x) ||
        !isfinite(a.actor_world_y) || !isfinite(a.target_world_x) ||
        !isfinite(a.target_world_y) || !isfinite(a.actor_position2d_x) ||
        !isfinite(a.actor_position2d_y) || !isfinite(a.slot_projected_x) ||
        !isfinite(a.slot_projected_y) || !isfinite(a.next_attack_depth_min) ||
        !isfinite(a.next_attack_depth_max) || !isfinite(a.extra_lunge_reach) ||
        a.next_attack_depth_min>a.next_attack_depth_max || a.extra_lunge_reach<0.0f)
        return MARVEL_COMBO_UNSUPPORTED;

    const float dx=a.actor_position2d_x-a.slot_projected_x;
    const float dy=a.actor_position2d_y-a.slot_projected_y;
    /* Source uses >36 as the path to the further geometry checks, not
     * a detached reach blanket for the whole combo. */
    if (dx*dx+dy*dy<=36.0f)
        return MARVEL_COMBO_CONTINUE;
    const float lo=fminf(a.target_world_x,a.slot_projected_x);
    const float hi=fmaxf(a.target_world_x,a.slot_projected_x);
    if (includes(a.next_attack_depth_min,a.next_attack_depth_max,
                 a.target_world_y-a.actor_world_y) &&
        includes(lo,hi,a.actor_world_x))
        return MARVEL_COMBO_CONTINUE;
    if (a.keep_speed_for_combo &&
        includes(lo-a.extra_lunge_reach,hi+a.extra_lunge_reach,a.actor_world_x))
        return MARVEL_COMBO_LUNGE;
    return MARVEL_COMBO_END;
}

bool marvel_bug_combo_lunge(MarvelBugLungeInput a,MarvelBugLunge *l)
{
    if (!l || !isfinite(a.actual_speed_y) || !isfinite(a.actual_speed_z) ||
        !isfinite(a.gravity_accel) || !isfinite(a.gravity_max_speed) ||
        !isfinite(a.shared_lunge_speed) ||
        (a.horizontal_facing!=-1 && a.horizontal_facing!=1))
        return false;
    /* If the sign to the target is zero or points against facing, stock
     * explicitly uses facing; otherwise the two signs are already equal. */
    *l=(MarvelBugLunge){.shared_lunge_accel=120.0f,
        .speed_x=a.shared_lunge_speed*(float)a.horizontal_facing,
        .speed_y=a.actual_speed_y,.speed_z=a.actual_speed_z,
        .accel_x=120.0f,.accel_y=120.0f,.accel_z=a.gravity_accel,
        .max_x=0.0f,.max_y=0.0f,.max_z=a.gravity_max_speed};
    return true;
}
