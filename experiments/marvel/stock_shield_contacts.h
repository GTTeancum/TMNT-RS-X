#ifndef MARVEL_STOCK_SHIELD_CONTACTS_H
#define MARVEL_STOCK_SHIELD_CONTACTS_H
#include <stdbool.h>
#include <stddef.h>

typedef enum MarvelStockShieldSetup {
    MARVEL_STOCK_SHIELD_BLOCKER, MARVEL_STOCK_WEAK_SPOTS, MARVEL_STOCK_PERFECT_DODGER
} MarvelStockShieldSetup;

typedef struct MarvelStockShieldContact {
    bool has_body_shield, has_box_record;
    unsigned actual_box_type;
    bool owner_animator_present, owner_is_projectile,owner_is_character,owner_grounded;
    bool owner_facing_right,defender_facing_right;
    float owner_world_x,defender_world_x,owner_actual_x_speed;
} MarvelStockShieldContact;

bool marvel_stock_valid_shield(MarvelStockShieldContact x);

typedef bool (*MarvelShieldContactRead)(void *,int,MarvelStockShieldContact *);

/* Exact contact list behavior: preserve index positions and -1 invalid
 * sentinels. Current DamageInfoEx and box info come from live callbacks. */
bool marvel_stock_filter_defender_contacts(bool damage_is_extended,MarvelStockShieldSetup setup,
    int *indices,size_t n,MarvelShieldContactRead read,void *ctx,bool *dodged);

typedef enum MarvelStockShieldAction {
    MARVEL_SHIELD_NOT_HANDLED,MARVEL_SHIELD_PASS_THROUGH,MARVEL_SHIELD_CONSUME_AND_BLOCK
} MarvelStockShieldAction;

MarvelStockShieldAction marvel_stock_shield_result(bool used_for_grab,bool can_block,
    bool auto_blocks,bool shield_breaker,bool stock_shield_block_type);

#endif
