#ifndef MARVEL_COOKED_BUG_ATTACKS_H
#define MARVEL_COOKED_BUG_ATTACKS_H
#include "cooked_attack_list.h"
#include "native_bug_attack_core.h"

enum { MARVEL_BUG_COOKED_ENTRIES=3, MARVEL_BUG_COOKED_UNIQUE_STRIKES=3,
       MARVEL_BUG_COOKED_STEPS_LIMIT=3 };

typedef struct MarvelCookedBugEntry {
    MarvelCookedAttackReference group;
    MarvelCookedAttackReference step[MARVEL_BUG_COOKED_STEPS_LIMIT];
    size_t step_count;
    MarvelCookedBytes state_indexed,state;
    MarvelCookedGuid id;
    int32_t weight,block_counter,grudge,post_grudge,proximity,extra_chance;
    float cooldown,hp[2],min_distance,post_recovery_move_delay,priority_delay;
    bool down,straight,up,limited_projectile;
    bool requires_slot,requires_flight,requires_ground,move_to_range,move_to_position;
} MarvelCookedBugEntry;
typedef struct MarvelCookedOpeningBugAttacks {
    MarvelCookedBugEntry entry[MARVEL_BUG_COOKED_ENTRIES]; /* authored indices */
    MarvelCookedAttackRow strike[MARVEL_BUG_COOKED_UNIQUE_STRIKES]; /* Attack1, Attack3, Jump */
} MarvelCookedOpeningBugAttacks;

/* Receives a bounded actor cursor positioned by its actual typed Enemy reader
 * at melee-count (after MaxBlockCounterDelay). Advances through the melee
 * records, proximity settings and zero ranged count. No tag scanning allowed. */
bool marvel_cooked_opening_bug_attack_entries(MarvelCookedReader *,
                                             MarvelCookedBugEntry [MARVEL_BUG_COOKED_ENTRIES]);
/* Atomically closes actor GUID references against a whole cooked AttackList.
 * No name lookup or default damage. Buffers must remain alive for the views. */
bool marvel_cooked_opening_bug_attacks(MarvelCookedBytes,
                                      const MarvelCookedBugEntry [MARVEL_BUG_COOKED_ENTRIES],
                                      MarvelCookedOpeningBugAttacks *);
/* Bind one fully resolved row to the callback-driven attack-start module.
 * Parsed row still supplies damage/impulse data; runtime owns effects,
 * actual DamageInfo and playback. The handle must identify the live row. */
bool marvel_cooked_bug_native_strike(const MarvelCookedAttackRow *,MarvelBugStrikeProfile,uintptr_t,
                                    MarvelBugStrikeSpec *);
#endif
