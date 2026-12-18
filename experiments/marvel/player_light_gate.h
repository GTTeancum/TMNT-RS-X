#ifndef MARVEL_PLAYER_LIGHT_GATE_H
#define MARVEL_PLAYER_LIGHT_GATE_H
#include <stdbool.h>

typedef struct MarvelPlayerAttackGate {
    bool authority,ko,room_exit,has_control,spawn_dropping;
} MarvelPlayerAttackGate;

typedef bool (*MarvelPlayerConsumeEnergy)(void *,unsigned,bool);

/* Original Player.ShouldAttack call when reached by its actual FSM.
 * Keep UpdateBackBuffers, swap priority elsewhere, heavy attacks, and
 * the state transition separate; no general promise that this call runs
 * on every input press. */
bool marvel_player_should_attack(MarvelPlayerAttackGate info,float team_swap_ttl,
                                 float *normal_attack_ttl);

/* Original Player.TryStartAttack. Resolve the authored candidate first.
 * Even a zero-cost resolved attack goes through the live energy callback. */
bool marvel_player_try_start_attack(MarvelPlayerAttackGate info,bool resolved_candidate,
                                    unsigned authored_cost,bool power,
                                    MarvelPlayerConsumeEnergy consume,void *ctx);
#endif
