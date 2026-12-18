#ifndef MARVEL_STOCK_HURT_VIRTUAL_H
#define MARVEL_STOCK_HURT_VIRTUAL_H
#include "stock_hurt_health.h"

/* Source outer DamageInfoEx dispatch. Returning false from the function
 * means unsupported/missing native service; accepted==false is a stock
 * rejection. HP services must refer to the actual active hero or Bug. */
typedef struct MarvelStockPlayerHurtOps {
    void *ctx;
    bool has_authority,invulnerable_cheat;
    int32_t attack_energy_drain;
    int32_t (*read_energy)(void *);
    void (*set_energy_slot)(void *,int32_t);
    void (*set_combo_points)(void *,int32_t);
    void (*write_combo_packet_21_flag_8)(void *);
    bool (*is_in_knockdown)(void *);
    bool (*has_controller)(void *);
    void (*rumble)(void *,int motor_strength,float seconds);
} MarvelStockPlayerHurtOps;

bool marvel_stock_player_hurt(MarvelStockHurtHealth *, const MarvelStockHurtPrepared *,
                               uint32_t properties,const MarvelStockPlayerHurtOps *,
                               MarvelStockHurtHealthOutcome *);

typedef struct MarvelStockEnemyHurtOps {
    void *ctx;
    bool known_ordinary_direct_source; /* not projectile, grab owner, explosion, or thrown proxy */
    bool can_increase_player_combo;
    bool has_direct_player_owner,player_attack_stats,hero_swap_attack;
    int32_t attack_energy_cost;
    void (*increase_player_combo)(void *,bool free_attack,bool hero_swap);
    void (*reward_player_ko)(void *);
    void (*send_challenge_34)(void *);
} MarvelStockEnemyHurtOps;

bool marvel_stock_enemy_hurt(MarvelStockHurtHealth *,const MarvelStockHurtPrepared *,
                              uint32_t properties,const MarvelStockEnemyHurtOps *,
                              MarvelStockHurtHealthOutcome *);
#endif
