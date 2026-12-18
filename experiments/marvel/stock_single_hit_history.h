#ifndef MARVEL_STOCK_SINGLE_HIT_HISTORY_H
#define MARVEL_STOCK_SINGLE_HIT_HISTORY_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct MarvelStockAttackIDs { uint32_t next; } MarvelStockAttackIDs;
typedef struct MarvelStockHitHistory {
    uint32_t *actual_victim_ids;
    size_t count,capacity;
} MarvelStockHitHistory;

typedef struct MarvelStockHitInput {
    uint32_t attack_id;
    bool owner_exists,owner_can_hit_new_victim,ordinary_single_hit;
} MarvelStockHitInput;

void marvel_stock_attack_ids_init(MarvelStockAttackIDs *stream);
bool marvel_stock_attack_next_id(MarvelStockAttackIDs *stream,uint32_t *);
void marvel_stock_victim_hit_reset(MarvelStockHitHistory *history);
/* False return is unsupported, distinct from a valid ignored hit. */
bool marvel_stock_ignore_single_hit(const MarvelStockHitHistory *victim,
                                   MarvelStockHitInput a,bool *ignore);
bool marvel_stock_mark_single_hit(MarvelStockHitHistory *victim,MarvelStockHitInput a);
#endif
