#ifndef MARVEL_BUG_MELEE_CLIP_H
#define MARVEL_BUG_MELEE_CLIP_H
#include <stdbool.h>

typedef struct MarvelBugMeleeClipFrame {
    bool current_attack;
    bool resolved_supported_profile; /* These exact Attack1/Attack3 rows. */
    bool homing_timer_present;
    bool animator_finished;
    unsigned attack_phase;
    /* Determined by live animator name and authored group using the source
     * OrdinalIgnoreCase equality (including actual absent/empty names).
     * Don't substitute "running a similar animation". */
    bool live_matches_start,live_matches_loop,live_matches_recovery;
} MarvelBugMeleeClipFrame;

/* Bounded Character.UpdateAttack decision for authored no-loop,
 * no-recovery entries with no live homing clock. Caller handles a true
 * completion through BaseStateAttack, including possible combo or exit. */
bool marvel_bug_melee_clip_finished(MarvelBugMeleeClipFrame f,bool *finished);
#endif
