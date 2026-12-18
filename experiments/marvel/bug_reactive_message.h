#ifndef MARVEL_BUG_REACTIVE_MESSAGE_H
#define MARVEL_BUG_REACTIVE_MESSAGE_H
#include "game_rng.h"

typedef struct MarvelBugPlayerAttackMessage {
    unsigned enemy_state;
    bool normal_opening_melee, sender_is_current_target, damage_type_resolved;
    bool damage_type_can_block, block_even_if_unblockable;
    float actual_block_incoming_chance;
    int actual_preventive_max_distance;
} MarvelBugPlayerAttackMessage;

typedef struct MarvelBugReactiveOps {
    bool (*can_block)(void *);
    bool (*read_projected_points)(void *,float *bx,float *by,float *sx,float *sy);
    bool (*face_sender)(void *);
    bool (*change_to_live_block_state)(void *);
    bool (*send_self_event103_with_sender)(void *);
    bool (*clear_previous_projectile_flag)(void *);
} MarvelBugReactiveOps;

/* Enemy.OnPlayerStartedAttack (#38) on ordinary nonprojectile light
 * path. Caller invokes via the real Player.StartAttack broadcast after
 * Character.StartAttack; do not drive from proximity or a replay pin. */
bool marvel_bug_on_player_attack(const MarvelBugReactiveOps *ops,void *ctx,
                                 MarvelGameRng *rng,MarvelBugPlayerAttackMessage a);
#endif
