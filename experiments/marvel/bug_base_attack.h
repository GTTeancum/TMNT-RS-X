#ifndef MARVEL_BUG_BASE_ATTACK_H
#define MARVEL_BUG_BASE_ATTACK_H
#include <stdbool.h>

typedef enum MarvelBaseAttackEvent {
    MARVEL_BASE_ATTACK_ENTER,MARVEL_BASE_ATTACK_TICK,MARVEL_BASE_ATTACK_EXIT
} MarvelBaseAttackEvent;

typedef struct MarvelBaseAttackFrame {
    bool current_is_enemy_stats, change_target_on_start, face_target;
    bool fsm_changed, next_is_attack, next_delay_open, next_hop_open;
} MarvelBaseAttackFrame;

typedef struct MarvelBaseAttackOps {
    bool (*read)(void *,MarvelBaseAttackFrame *);
    bool (*update_target)(void *);
    bool (*face_current_target)(void *);
    bool (*start_current_attack)(void *,bool /* moving */,unsigned /* data type */,
                                 bool /* homing */,unsigned /* attack phase, 1 antic */);
    bool (*set_interrupted)(void *,bool);
    bool (*update_attack)(void *,float,unsigned,bool *finished);
    bool (*finish_attack)(void *);
    bool (*stop_attack)(void *,bool continuing);
} MarvelBaseAttackOps;

/* Stock local Enemy.BaseStateAttack callback ordering. Real callbacks own
 * the current attack, bound animation/body, interruptions and token/slot
 * control. This is not a substitute for the distinct Character attack core. */
bool marvel_bug_base_attack_dispatch(const MarvelBaseAttackOps *ops,void *ctx,
                                     MarvelBaseAttackEvent ev,float dt);
#endif
