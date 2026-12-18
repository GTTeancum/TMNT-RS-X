#ifndef MARVEL_ENEMY_ATTACK_TARGET_ELIGIBILITY_H
#define MARVEL_ENEMY_ATTACK_TARGET_ELIGIBILITY_H

#include <stdbool.h>
#include <stdint.h>

/* Borrowed facts from the actual already initialized typed settings.
 * No wire layout or second settings store is defined here. */
typedef struct MarvelEnemyTargetSettings {
    float hp_min,hp_max,depth_min,depth_max;
    float minimum_distance_squared; /* actual initialized _minDistSquare */
    int32_t category,direction;
    bool require_combat_slot,has_limited_reach_projectile;
    bool require_flight,require_ground,direction_up,direction_down,direction_straight;
} MarvelEnemyTargetSettings;

typedef struct MarvelEnemyEligibilityPosition { float x,y,z; } MarvelEnemyEligibilityPosition;

typedef struct MarvelEnemyTargetOps {
    void *ctx;
    bool (*hp_ratio)(void *,const void *actor,float *);
    bool (*position)(void *,const void *actor,MarvelEnemyEligibilityPosition *);
    bool (*flying)(void *,const void *actor,bool *); /* actual Enemy virtual */
    bool (*grounded)(void *,const void *actor,bool *); /* actual Actor2d virtual */
    bool (*flight_floor_offset)(void *,float *); /* mounted GameSettings */
} MarvelEnemyTargetOps;

/* Values correspond to the owned IsGoodForTarget branch result codes;
 * unavailable is distinct from ordinary rejection or acceptance. */
typedef enum MarvelEnemyTargetEligibility {
    MARVEL_ENEMY_TARGET_UNAVAILABLE=-1, MARVEL_ENEMY_TARGET_OK=0,
    MARVEL_ENEMY_TARGET_HP=4, MARVEL_ENEMY_TARGET_MISSING=5,
    MARVEL_ENEMY_TARGET_DEPTH=6, MARVEL_ENEMY_TARGET_PROJECTILE_RANGE=7,
    MARVEL_ENEMY_TARGET_FLIGHT=8, MARVEL_ENEMY_TARGET_GROUND=9,
    MARVEL_ENEMY_TARGET_DIRECTION_UP=10, MARVEL_ENEMY_TARGET_DIRECTION_STRAIGHT=11,
    MARVEL_ENEMY_TARGET_DIRECTION_DOWN=12
} MarvelEnemyTargetEligibility;

/* Only after the actual caller has captured its live target and resolved
 * the source settings. This is read-only compatibility, not ring/attack
 * admission. No generic hit, launch, token or actor/FSM effects. */
MarvelEnemyTargetEligibility marvel_enemy_attack_target_eligibility(
    const MarvelEnemyTargetOps *,const MarvelEnemyTargetSettings *,
    const void *attacker,const void *target,bool needs_depth_check);

/* Exact base physical Actor2d.IsOnGround branch (no subclass override).
 * Call only with genuine room/body facts where those flags are present. */
bool marvel_enemy_attack_base_ground(float time_off_ground,bool has_scene,
    bool has_body,bool displacement_enabled,bool is_3d,float speed_y,float speed_z);

#endif
