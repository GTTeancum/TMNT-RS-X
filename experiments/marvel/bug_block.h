#ifndef MARVEL_BUG_BLOCK_H
#define MARVEL_BUG_BLOCK_H

#include <stddef.h>

/* The scene owns FSM state, clip/physics effects, and per-attack ledgers. */
enum MarvelBlockMode {
    MARVEL_BLOCK_OTHER, MARVEL_BLOCK_ROAM, MARVEL_BLOCK_IDLE,
    MARVEL_BLOCK_SEEKING, MARVEL_BLOCK_DEFENDING
};
enum MarvelBlockDrawSite {
    MARVEL_BLOCK_DRAW_REACTIVE, MARVEL_BLOCK_DRAW_PREVENTIVE
};
typedef double (*MarvelBlockDraw)(void *context, enum MarvelBlockDrawSite site);

struct MarvelBugBlockConfig {
    float duration, preventive_period, incoming_chance, preventive_chance;
    float incoming_max_distance;
};

struct MarvelBugBlock {
    float preventive_remaining, hold_remaining;
};

enum MarvelShieldBoxKind {
    MARVEL_SHIELD_OTHER, MARVEL_SHIELD_FRONT, MARVEL_SHIELD_OMNIDIRECTIONAL
};

/* Only boxes already collected by ordinary melee mask/depth/rectangle tests. */
struct MarvelShieldContact {
    int box_id;
    enum MarvelShieldBoxKind kind;
};

void marvel_bug_block_reset(struct MarvelBugBlock *s, const struct MarvelBugBlockConfig *cfg);

/* Called synchronously on committed player ordinary melee start (not raw button).
 * Returns 1 to enter Block now, face the sender, and play Block clip.
 * Deliberately draws before CanBlock and distance checks, as in the source.
 */
int marvel_bug_block_react(struct MarvelBugBlock *s, const struct MarvelBugBlockConfig *cfg,
                           enum MarvelBlockMode mode, int sender_is_target,
                           int has_damage_type, int can_be_blocked, int can_block,
                           float bug_x, float bug_y, float sender_x, float sender_y,
                           MarvelBlockDraw draw, void *draw_context);

/* Called ONLY when the FSM's late Idle branch is actually reached.
 * Returns 1 to enter Block now, keeping the existing facing.
 */
int marvel_bug_block_idle(struct MarvelBugBlock *s, const struct MarvelBugBlockConfig *cfg,
                          int has_target, int can_block, float dt,
                          MarvelBlockDraw draw, void *draw_context);

/* During state-22 FSM tick, return 1 to go to Idle; no clip-finished condition.
 * Do not pause for personal hitstop if entrant still receives a normal FSM tick.
 */
int marvel_bug_block_tick_hold(struct MarvelBugBlock *s, float dt);

/* Call AFTER the actor FSM tick, every normal Enemy.Tick that reaches the
 * not-KO timer section (including ticks where late Idle also subtracted).
 */
void marvel_bug_block_after_fsm(struct MarvelBugBlock *s, int is_ko, float dt);

/* For ordinary grounded Character melee into Bug shield setup 0:
 * Return the first valid shield overlap's box_id; discards every other
 * candidate if nonnegative. -1 leaves the candidate list unchanged.
 */
int marvel_bug_block_choose_shield(const struct MarvelShieldContact *contacts, size_t n,
                                   float attacker_x, int attacker_right,
                                   float victim_x, int victim_right);

/* Successful Block branch for the chosen shield, after ShouldIgnoreAttack
 * and any parry route. Failure does not mean the shield passes the attack
 * through: the scene should apply its normal shield fallback semantics.
 */
int marvel_bug_block_succeeds(int can_be_blocked, int has_valid_shield, int can_block,
                              int is_ko, int hurt, int ko_state, int knockdown,
                              int thrown, int excluded_state_17);

#endif
