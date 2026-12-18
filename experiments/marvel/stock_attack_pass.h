#ifndef MARVEL_STOCK_ATTACK_PASS_H
#define MARVEL_STOCK_ATTACK_PASS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "stock_combat_boxes.h"

enum { MARVEL_ATTACK_CACHE_LIMIT=1024,MARVEL_ATTACK_CONTACT_LIMIT=64 };
typedef uint32_t MarvelAttackActor;
typedef struct MarvelAttackSet { MarvelAttackActor id[MARVEL_ATTACK_CACHE_LIMIT]; size_t count; } MarvelAttackSet;
typedef struct MarvelAttackCaches {
    MarvelAttackSet attacker,defender,enemy,friendly;
} MarvelAttackCaches;

typedef struct MarvelAttackInvalidation {
    MarvelAttackActor actual_object;
    bool active,body_present,body_enabled,authority;
    bool type_can_use_default_boxes; /* actual HasDynamicBoxes. */
    bool attack_has_nonempty,vulnerability_has_nonempty;
    unsigned attack_flags,vulnerability_flags;
} MarvelAttackInvalidation;

/* Apply in the source invalidation enumerator's actual order. Old retained
 * entries are not resorted, and newly added entries append once. Scope
 * requires the normal local authoritative route, not multiplayer fallback. */
bool marvel_stock_attack_cache_update(MarvelAttackCaches *s,const MarvelAttackInvalidation *v,size_t count);
/* .NET Framework HashSet<runtime object> receives only Add/Clear on this
 * local route. Append first distinct identity in the actual invalidation
 * call order. It is not the actor registry, draw order, or GUID sorting. */
typedef struct MarvelStockPendingAttacks {
    MarvelAttackSet dirty_objects;
    bool draining;
} MarvelStockPendingAttacks;
typedef struct MarvelStockAttackDrainOps {
    void *ctx;
    bool (*read_and_enqueue_live_body)(void *,MarvelAttackActor,bool *body_present,bool *body_enabled);
    bool (*read_live_attack_flags)(void *,MarvelAttackActor,MarvelAttackInvalidation *);
} MarvelStockAttackDrainOps;
bool marvel_stock_attack_invalidate(MarvelStockPendingAttacks *,MarvelAttackActor,
                                    bool disable_invalidate,bool collision_manager_can_treat);
bool marvel_stock_attack_drain(MarvelStockPendingAttacks *,MarvelAttackCaches *,
                               const MarvelStockAttackDrainOps *);
bool marvel_stock_rect_is_empty(MarvelStockRect r);

/* Original first-stage candidate geometry from live rectangle origin,
 * actor raw world position and stock actor range properties. */
bool marvel_stock_attack_quadrant_candidate(MarvelStockRect rect,
    float attack_range_x,float attack_range_y,float defender_world_x,float defender_world_y,
    float vulnerability_range_x,float vulnerability_range_y);

typedef struct MarvelLiveAttackBox {
    MarvelStockRect box;
    unsigned target_flags;
    bool damage_present;
    uintptr_t damage_handle; /* Real current damage record; not damage data. */
} MarvelLiveAttackBox;

typedef struct MarvelStockAttackOps {
    bool (*should_process)(void *,MarvelAttackActor,bool *);
    bool (*skip_vulnerability)(void *,MarvelAttackActor,bool *);
    bool (*attack_count)(void *,MarvelAttackActor,unsigned *);
    bool (*attack_read)(void *,MarvelAttackActor,unsigned,MarvelLiveAttackBox *);
    /* Receives stock 256-unit quadrant inputs through the real adapter.
     * Return false for unsupported; eligible=false is only the
     * engine's actual range/candidate early-out. */
    bool (*candidate)(void *,MarvelAttackActor,const MarvelLiveAttackBox *,MarvelAttackActor,bool *eligible);
    bool (*vulnerability_count)(void *,MarvelAttackActor,unsigned *);
    bool (*intersects_one)(void *,MarvelAttackActor,unsigned,const MarvelLiveAttackBox *,
                           MarvelAttackActor,unsigned,bool *);
    bool (*attacker_contact_hook)(void *,MarvelAttackActor,MarvelAttackActor,int *,size_t *,size_t);
    bool (*defender_contact_hook)(void *,MarvelAttackActor,uintptr_t,int *,size_t *,size_t,bool *);
    /* Normal apply must resolve the indexed vulnerability box and its flags
     * again now, not reuse earlier detection geometry. Dodged includes -1. */
    bool (*apply)(void *,MarvelAttackActor,unsigned,const MarvelLiveAttackBox *,
                  MarvelAttackActor,int,bool dodged);
} MarvelStockAttackOps;

bool marvel_stock_attack_pass(const MarvelAttackCaches *c,const MarvelStockAttackOps *ops,void *ctx);
#endif
