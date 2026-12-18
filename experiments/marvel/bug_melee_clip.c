#include "bug_melee_clip.h"

bool marvel_bug_melee_clip_finished(MarvelBugMeleeClipFrame f,bool *finished)
{
    if (!finished) return false;
    if (!f.current_attack) {
        *finished=true;
        return true;
    }
    if (!f.resolved_supported_profile || f.homing_timer_present)
        return false;
    *finished=f.animator_finished &&
        (f.live_matches_start || f.attack_phase==1 ||
         (f.attack_phase==3 && f.live_matches_loop) || f.live_matches_recovery);
    return true;
}
