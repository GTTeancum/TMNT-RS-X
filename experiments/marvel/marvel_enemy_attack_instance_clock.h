#ifndef MARVEL_ENEMY_ATTACK_INSTANCE_CLOCK_H
#define MARVEL_ENEMY_ATTACK_INSTANCE_CLOCK_H

#include <stdbool.h>
#include <stddef.h>

typedef struct MarvelEnemyAttackInstanceClock {
    float cooldown, priority_timer;
} MarvelEnemyAttackInstanceClock;

/* Product actor view over the actor's actual allocation, not a registry,
 * explicit picker, current attack pointer, or duplicate CombatRing state.
 * Native loader owns the disjoint storage slice for this actor through
 * fixed pool rebind/reset; no API here allocates or retains borrowed assets. */
typedef struct MarvelEnemyAttackClockView {
    MarvelEnemyAttackInstanceClock *bank;
    size_t melee_count,ranged_count;
} MarvelEnemyAttackClockView;

/* Exact slice capacity only; row counts must come from the authenticated
 * ordered settings after actual native materialization, never fixed slots. */
bool marvel_enemy_attack_clock_attach(MarvelEnemyAttackClockView *,
    MarvelEnemyAttackInstanceClock *bank,size_t bank_count,size_t melee_count,size_t ranged_count);

/* Base Enemy Reset after source-equivalent Settings.Setup. Reset native
 * reused entries only, not selected settings, selection-delay or current
 * Character attack fields, which have their own owners/transitions. */
void marvel_enemy_attack_clock_reset_instances(const MarvelEnemyAttackClockView *);

/* Exactly once at the actual early Enemy.Tick edge before Character.Tick,
 * not PostTick/render/selection or authority-gated combat. The independent
 * borrowed selector timer must be the actual actor-owned timer; do not
 * pass the existing generic attack cooldown. */
void marvel_enemy_attack_clock_tick(const MarvelEnemyAttackClockView *,
    float *select_next_attack_check_timer,float delta);

/* Index only after the actual selected settings identifies a coherent
 * owner family and its original InternalIndex. No attack-list ordinal
 * lookups through these mutable timers. */
MarvelEnemyAttackInstanceClock *marvel_enemy_attack_clock_entry(
    const MarvelEnemyAttackClockView *,bool ranged,size_t settings_index);

/* At commitment of actual EnemyAttackSettings instance (before current
 * step/state selection), write its real supplied authored cooldown. */
void marvel_enemy_attack_clock_apply_cooldown(MarvelEnemyAttackInstanceClock *,float authored);

#endif
