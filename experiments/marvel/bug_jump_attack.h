#ifndef MARVEL_BUG_JUMP_ATTACK_H
#define MARVEL_BUG_JUMP_ATTACK_H
#include <stdbool.h>
#include <stdint.h>

typedef enum MarvelJumpAttackEvent {
    MARVEL_JUMP_ATTACK_ENTER, MARVEL_JUMP_ATTACK_TICK, MARVEL_JUMP_ATTACK_EXIT
} MarvelJumpAttackEvent;

typedef enum MarvelJumpAttackOp {
    MARVEL_JUMP_CLEAR_FLYING, MARVEL_JUMP_BASE_ENTER, MARVEL_JUMP_BASE_EXIT,
    MARVEL_JUMP_SET_PHASE, MARVEL_JUMP_PLAY_ATTACK_CLIP, MARVEL_JUMP_PLAY_LAND,
    MARVEL_JUMP_CHANGE_TO_IDLE_STATE
} MarvelJumpAttackOp;

typedef enum MarvelJumpAttackClip {
    MARVEL_JUMP_LOOP, MARVEL_JUMP_RECOVERY
} MarvelJumpAttackClip;

typedef struct MarvelJumpAttackObservation {
    bool current_attack, animator_finished, on_ground, land_clip_exists;
    unsigned phase;
    float actual_z_speed;
} MarvelJumpAttackObservation;

typedef bool (*MarvelJumpRead)(void *,MarvelJumpAttackObservation *);
typedef bool (*MarvelJumpApply)(void *,MarvelJumpAttackOp,unsigned,float);

typedef struct MarvelJumpAttackOps {
    MarvelJumpRead read;
    MarvelJumpApply apply;
} MarvelJumpAttackOps;

/* StateJumpAttack only. Resolve actual phase, frame completion, rigid body
 * velocity, prior-history IsOnGround and clip IDs live. The caller owns
 * original BaseStateAttack, currentAttack, animation machinery, motion and
 * damage. Observer/command calls are synchronous like the source FSM. */
bool marvel_bug_jump_attack_dispatch(const MarvelJumpAttackOps *ops,void *ctx,
                                     MarvelJumpAttackEvent ev,float dt);
#endif
