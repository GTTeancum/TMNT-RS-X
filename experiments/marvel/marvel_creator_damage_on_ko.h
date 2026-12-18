#ifndef MARVEL_CREATOR_DAMAGE_ON_KO_H
#define MARVEL_CREATOR_DAMAGE_ON_KO_H

#include <stdbool.h>
#include <stdint.h>

typedef struct MarvelCreatorActor MarvelCreatorActor;
typedef struct MarvelCreatorAttack MarvelCreatorAttack;

typedef enum MarvelCreatorKODecision {
    MARVEL_CREATOR_KO_UNAVAILABLE,
    MARVEL_CREATOR_KO_NO_ATTACK,
    MARVEL_CREATOR_KO_DISPATCHED
} MarvelCreatorKODecision;

typedef struct MarvelCreatorKOOps {
    void *ctx;
    /* Live positively identified TrooperShield or EnemyRusher original
     * override, including only descendants which inherit that override. */
    bool (*uses_original_creator_damage_override)(void *,MarvelCreatorActor *);
    bool (*has_authority)(void *,MarvelCreatorActor *);
    int32_t (*hp)(void *,MarvelCreatorActor *);
    bool (*damage_creator_on_ko)(void *,MarvelCreatorActor *);
    MarvelCreatorActor *(*creator)(void *,MarvelCreatorActor *);
    const MarvelCreatorAttack *(*get_creator_damage_attack)(void *,MarvelCreatorActor *);
    /* Preflight the real supported recipient, generation and virtual
     * ApplyAttack path. False must not consume an attack ID or mutate either
     * actor. Never replace this with box iteration or ApplyAttackDirect.
     * True denotes dispatch, not positive damage or successful hit. */
    bool (*generate_and_apply_boxed_attack)(void *,MarvelCreatorActor *target,
        MarvelCreatorActor *attacker,int attack_box,const MarvelCreatorAttack *,
        int vulnerability_box);
} MarvelCreatorKOOps;

/* Only immediately after the original Enemy.ProcessAttackResult returns.
 * damage_done is that exact incoming AttackResult field (ordinary Hurt:
 * before-CurrentHP minus after-CurrentHP captured before base processing).
 * Not an outgoing attack result, pending result enum or just-died latch. */
MarvelCreatorKODecision marvel_creator_damage_on_ko_after_enemy_result(
    const MarvelCreatorKOOps *,MarvelCreatorActor *defeated,int32_t damage_done);

#endif
