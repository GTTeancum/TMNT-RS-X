#ifndef MARVEL_STOCK_OPENING_ENEMY_CLOCK_H
#define MARVEL_STOCK_OPENING_ENEMY_CLOCK_H
#include "stock_actor_fsm.h"
#include "stock_character_clock.h"

typedef struct MarvelStockEnemyAttackClock {
    float cooldown,priority_age;
} MarvelStockEnemyAttackClock;

typedef struct MarvelStockOpeningEnemyClock {
    const MarvelStockCharacterClock *base;
    MarvelStockFsm *nested_spawn;
    MarvelStockFsmInvoke nested_callback;
    void *actor;
    void *nested_owner;
    MarvelStockEnemyAttackClock *melee_clocks;
    size_t melee_count;
    float seek_failure,next_attack_check;
    float attack_cooldown,quick_ranged_check;
    float switch_flying_target,flying_recovery;
    float roam_during_attack,movement_cooldown;
    float reaction_cooldown,block_check,grudge_remember;
    bool has_roam_during_attack;
} MarvelStockOpeningEnemyClock;

typedef struct MarvelStockOpeningEnemyLive {
    bool authority,can_process_attack_cooldown,spawn_done_or_missing;
    bool known_grounded_bug,ranged_or_proximity_subtype,has_body,body_enabled;
    bool visible,ko_state,scene_screen_valid;
    float world_x;
    int screen_left,screen_right;
    bool can_tick_grudge,ko,dead,has_block_owner,block_owner_done;
    bool darken_on_death;
} MarvelStockOpeningEnemyLive;
typedef struct MarvelStockOpeningEnemyOps {
    bool (*read)(void *,MarvelStockOpeningEnemyLive *);
    bool (*release_deferred_ring)(void *);
    bool (*refresh_death_tint)(void *);
    bool (*kill_outside_camera)(void *);
    bool (*publish_counter_state_latches)(void *);
    bool (*clear_camera_owner)(void *);
    bool (*do_grab_check)(void *); /* stock call may reject ordinary Bugs */
} MarvelStockOpeningEnemyOps;

bool marvel_stock_opening_enemy_pre(MarvelStockOpeningEnemyClock *,float dt);
bool marvel_stock_opening_enemy_tick(MarvelStockOpeningEnemyClock *,const MarvelStockOpeningEnemyOps *,float dt);
bool marvel_stock_opening_enemy_post(MarvelStockOpeningEnemyClock *,const MarvelStockOpeningEnemyOps *,float dt);
#endif
