#ifndef MARVEL_OBJECTIVE_EVENT_ADAPTER_H
#define MARVEL_OBJECTIVE_EVENT_ADAPTER_H

#include "marvel_objective_attack_match.h"
#include "challenge.h"
#include "scene.h"

typedef enum MarvelObjectiveEventKind {
    /* Translate native publisher semantics, not message integer values. */
    MARVEL_OBJECTIVE_DAMAGE_RESULT, MARVEL_OBJECTIVE_ENEMY_DEFEATED,
    MARVEL_OBJECTIVE_TOSSED_ENEMY_IN_PIT, MARVEL_OBJECTIVE_BREAKABLE_DEATH
} MarvelObjectiveEventKind;

typedef enum MarvelObjectiveActorKind {
    MARVEL_OBJECTIVE_ACTOR_OTHER, MARVEL_OBJECTIVE_ACTOR_PLAYER,
    MARVEL_OBJECTIVE_ACTOR_ENEMY, MARVEL_OBJECTIVE_ACTOR_PROJECTILE,
    MARVEL_OBJECTIVE_ACTOR_BREAKABLE
} MarvelObjectiveActorKind;

typedef struct MarvelObjectiveActorView {
    MarvelObjectiveActorKind kind; /* actual role/interface of this actor */
    bool has_id,local_player,has_current_hero,has_special_instance;
    MarvelCookedGuid actor_id;
    MarvelCookedBytes exact_object_name;
    int32_t current_hero_index,special_instance;
    const SceneObject *projectile_owner,*enemy_last_attacker;
} MarvelObjectiveActorView;

typedef struct MarvelObjectiveEvent {
    MarvelObjectiveEventKind kind;
    const SceneObject *victim,*attacker_or_thrower;
    bool did_damage,has_attack_stats,has_damage_instance;
    MarvelCookedGuid attack_stats_id;
    int32_t damage_instance;
} MarvelObjectiveEvent;

/* This extension stores only the exact authored policy's dedup identities.
 * Existing Challenge continues to own remaining/count/completed/failed.
 * Native stage owner supplies scratch-sized storage and resets it for every
 * actual challenge reset, not per actor, hit, or camera block. */
typedef struct MarvelObjectiveIdentity {
    const Challenge *owner;
    MarvelCookedGuid objective;
    MarvelCookedStageChallengeType kind;
    MarvelCookedGuid *victims;
    size_t victim_count,victim_capacity;
    int32_t *damages;
    size_t damage_count,damage_capacity;
    int32_t last_token; /* native initial -1 for both damage and special buckets */
} MarvelObjectiveIdentity;

typedef struct MarvelObjectiveAdapterOps {
    void *ctx;
    bool (*actor_view)(void *,Scene *,const SceneObject *,MarvelObjectiveActorView *);
    bool (*resolve_character_index)(void *,MarvelCookedBytes,int32_t *);
    /* Call existing owner RemainingCount setter with Marvel-specific
     * terminal/reward policy. This adapter never completes, saves, gives
     * TMNT points, or writes a bypass flag itself. */
    bool (*set_remaining)(void *,Scene *,Challenge *,const MarvelCookedStageChallenge *,int32_t);
} MarvelObjectiveAdapterOps;

typedef enum MarvelObjectiveEventResult {
    MARVEL_OBJECTIVE_EVENT_IGNORED, MARVEL_OBJECTIVE_EVENT_TRACKED,
    MARVEL_OBJECTIVE_EVENT_UPDATED, MARVEL_OBJECTIVE_EVENT_UNSUPPORTED,
    MARVEL_OBJECTIVE_EVENT_INVALID, MARVEL_OBJECTIVE_EVENT_NO_CAPACITY,
    MARVEL_OBJECTIVE_EVENT_OWNER_ERROR
} MarvelObjectiveEventResult;

bool marvel_objective_identity_reset(MarvelObjectiveIdentity *,const Challenge *,
    const MarvelCookedStageChallenge *,MarvelCookedGuid *victims,size_t victim_capacity,
    int32_t *damages,size_t damage_capacity);
MarvelObjectiveEventResult marvel_objective_dispatch_identity(Scene *,Challenge *,
    const MarvelCookedStageChallenge *,MarvelObjectiveIdentity *,
    const MarvelObjectiveAdapterOps *,const MarvelObjectiveEvent *);

#endif
