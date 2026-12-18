#ifndef MARVEL_ENEMY_SHOULD_FLY_H
#define MARVEL_ENEMY_SHOULD_FLY_H

#include <stdbool.h>
#include <stdint.h>

typedef enum MarvelEnemyFlightDecisionRoute {
    MARVEL_ENEMY_FLIGHT_DECISION_UNBOUND,
    MARVEL_ENEMY_FLIGHT_DECISION_VERIFIED_BASE
} MarvelEnemyFlightDecisionRoute;

/* All reads refer to this exact live actor/selected attack/target or actual
 * source settings, not to pooled names, current camera, or guessed floor.
 * A successfully observed absent target/trigger is distinct from a failed read. */
typedef struct MarvelEnemyFlightDecisionOps {
    void *ctx;
    bool (*is_flying)(void *,const void *,bool *);
    bool (*active_playfield_flags_at_position2d)(void *,const void *,uint32_t *);
    bool (*limited_by_camblock)(void *,const void *,bool *);
    bool (*find_actual_enemy_camblock)(void *,const void *,const void **);
    bool (*camblock_can_enter_flight)(void *,const void *,bool *);
    bool (*can_switch_to_target)(void *,const void *,bool *);
    bool (*get_current_target)(void *,const void *,const void **);
    /* Actual absent selected attack reports successful false. Bad binding
     * or an unreadable selected typed attack is failure, not absence. */
    bool (*selected_attack_requires_flight)(void *,const void *,bool *);
    bool (*switch_delay_timer)(void *,const void *,float *);
    bool (*target_live_z)(void *,const void *,float *);
    bool (*retained_floor_height_ignoring_pits)(void *,const void *,float *);
    bool (*authored_global_flight_floor_offset)(void *,float *);
    bool (*recover_delay_timer)(void *,const void *,float *);
    bool (*is_authored_flying_type)(void *,const void *,bool *);
} MarvelEnemyFlightDecisionOps;

/* Exact base Enemy.ShouldBeFlying decision, not its override dispatch,
 * mode change, Idle/Fly animation, spatial integration, or camera tally.
 * No output change on missing proof/failed read. */
bool marvel_enemy_should_fly(MarvelEnemyFlightDecisionRoute,
    const void *enemy,const MarvelEnemyFlightDecisionOps *,bool *out);

#endif
