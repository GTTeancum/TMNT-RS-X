#ifndef MARVEL_STOCK_ATTACK_OUTCOME_H
#define MARVEL_STOCK_ATTACK_OUTCOME_H
#include "solo_body_contact.h"

typedef enum MarvelStockOutcomeActor { MARVEL_OUTCOME_PLAYER,MARVEL_OUTCOME_ENEMY } MarvelStockOutcomeActor;
typedef struct MarvelStockOutcomeResult {
    unsigned kind;
    bool extended,victim_present,victim_is_enemy,victim_is_character;
    bool ordinary_local_opponent;
    uintptr_t victim;
} MarvelStockOutcomeResult;
typedef struct MarvelStockOutcomeLive {
    bool has_current_damage,has_current_attack,stop_displacement_on_impact;
    float vertical_impulse,horizontal_speed_factor;
} MarvelStockOutcomeLive;
typedef struct MarvelStockOutcomeOps {
    void *ctx;
    void (*spawn_hit_fx)(void *,const MarvelStockOutcomeResult *);
    MarvelStockOutcomeLive (*read_current_attack)(void *);
    void (*mark_current_damage_has_hit)(void *);
    void (*refresh_in_combat_timer)(void *);
    bool (*enemy_in_team_swap_range)(void *,uintptr_t victim);
    void (*set_team_swap_target)(void *,uintptr_t victim);
    bool (*player_is_on_ground)(void *); /* Player override includes flying */
    bool (*is_in_air_attack)(void *);
    bool (*has_air_attack_ground_impact)(void *);
    void (*append_ground_impact_target)(void *,uintptr_t victim);
    bool (*current_damage_has_hit)(void *);
    bool (*is_in_aerial_attack)(void *); /* distinct source predicate */
    bool (*enemy_in_stagger_state_12)(void *);
    bool (*start_stagger)(void *,uintptr_t victim_character_or_zero);
    void (*enemy_apply_parry_stagger_pushback)(void *); /* live position and normalized XY */
} MarvelStockOutcomeOps;

/* Invoke only after the victim's synchronous ApplyAttack/ProcessAttackResult.
 * Resolved means there is a stock attack result, not necessarily HP loss.
 * Ordinary solo opponent scope excludes grab result 8 and ally hits. */
bool marvel_stock_attack_outcome(MarvelStockOutcomeActor,MarvelSoloBody *,
                                  MarvelStockOutcomeResult,const MarvelStockOutcomeOps *);
typedef struct MarvelStockAttackExtra {
    int32_t hp,hp_lost,reinforced_hp_lost;
    bool is_dead,flipped;
    MarvelRingPoint position;
} MarvelStockAttackExtra;
typedef struct MarvelStockVictimDispatch {
    void *ctx;
    bool local_authority_or_disconnected;
    int32_t (*current_hp)(void *);
    int32_t (*reinforced_hp)(void *);
    bool (*is_dead)(void *);
    bool (*horizontal_flip)(void *);
    MarvelRingPoint (*position)(void *);
    void (*set_pending_result)(void *,void *live_result);
    void (*process_attack_result)(void *,void *live_result,bool remote);
    void (*send_to_all_33)(void *,void *live_result,MarvelStockAttackExtra,
                            bool dispatch_as_urgent,bool immediate);
} MarvelStockVictimDispatch;

/* Local Character.InternalProcessAttackResult. Values lost are computed
 * before the reaction; reported HP/dead/pose is read after that reaction. */
bool marvel_stock_victim_dispatch(const MarvelStockVictimDispatch *,void *live_result,
                                  int32_t old_hp,int32_t old_reinforced_hp);
#endif
