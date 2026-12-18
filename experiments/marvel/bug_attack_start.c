#include "bug_attack_start.h"
#include <math.h>

void marvel_bug_attack_instance_reset(MarvelBugAttackInstance *a)
{
    *a=(MarvelBugAttackInstance){0};
}

bool marvel_bug_attack_instance_tick(MarvelBugAttackInstance *a,float dt)
{
    if (!a || !isfinite(dt) || dt<0.0f ||
        !isfinite(a->cooldown) || !isfinite(a->priority_timer))
        return false;
    /* A cooldown crossing zero still takes this branch; priority
     * only accumulates on a later call when already <=0 at entry. */
    if (a->cooldown>0.0f)
        a->cooldown-=dt;
    else
        a->priority_timer+=dt;
    return true;
}

bool marvel_bug_attack_start(const MarvelBugAttackStartOps *ops,void *ctx,
                             MarvelBugAttackInstance melee[3],
                             MarvelBugChooser *chooser,MarvelBugAttackStart a)
{
    if (!ops || !melee || !chooser || !ops->set_current_step ||
        !ops->set_current_entry || !ops->resolve_and_set_current_attack ||
        !ops->change_state || a.selected_entry<MARVEL_BUG_ATTACK1 ||
        a.selected_entry>MARVEL_BUG_ATTACK_JUMP || a.requires_move_to_start ||
        !isfinite(a.authored_cooldown) || a.authored_cooldown<0.0f ||
        a.original_state!=(a.selected_entry==MARVEL_BUG_ATTACK_JUMP?24u:9u))
        return false;

    /* The actual inline melee order is ordinary, combo, jump. Apply the
     * per-entry cooldown before current-step/clip changes; caller's body
     * animation and ring integration still run synchronously. */
    const unsigned i=(unsigned)a.selected_entry-1;
    melee[i].cooldown=a.authored_cooldown;
    melee[i].priority_timer=0.0f;
    if (!ops->set_current_step(ctx,0) ||
        !ops->set_current_entry(ctx,a.selected_entry) ||
        !ops->resolve_and_set_current_attack(ctx,a.selected_entry,0))
        return false;
    chooser->selected=MARVEL_BUG_NO_ATTACK;
    chooser->next_check=0.0f;
    return ops->change_state(ctx,a.original_state);
}
