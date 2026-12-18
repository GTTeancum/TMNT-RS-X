#ifndef MARVEL_STOCK_BODY_PAIRS_H
#define MARVEL_STOCK_BODY_PAIRS_H

#include "stock_displacement.h"

enum { MARVEL_BODY_PAIR_KNOWN_BITS=11, MARVEL_BODY_PAIR_ENUM_COUNT=13 };

typedef struct MarvelBodyPairItem {
    MarvelSoloBody *body;
    MarvelStockDisplacement *motion;
    void *owner;
    struct MarvelBodyPairItem *link_parent;
    struct MarvelBodyPairItem *pushed_against;
    unsigned playfield_type;
    MarvelRingPoint link_displacement;
    bool owner_in_active_scene, main_owner_body, links_collided_objects, has_linked_children;
    bool link_ignore, fallthrough_link, can_go_up_through, disable_repulse_x, disable_repulse_y;
} MarvelBodyPairItem;
typedef struct MarvelBodyPairList {
    MarvelBodyPairItem **item;
    size_t count,capacity; /* real ordered registry memory, caller-owned */
} MarvelBodyPairList;
typedef struct MarvelBodyPairCache {
    MarvelBodyPairList active,needs_test,bucket[MARVEL_BODY_PAIR_KNOWN_BITS];
} MarvelBodyPairCache;
typedef struct MarvelStockPendingBodies {
    MarvelBodyPairList batch;
    bool draining;
} MarvelStockPendingBodies;
typedef struct MarvelBodyPairStats {
    size_t tested,solved_with_owner;
} MarvelBodyPairStats;
typedef struct MarvelBodyPairOps {
    /* Real synchronous owner callback, default GameObject returns true.
     * Use false return for unsupported receipt; a veto uses accepted=false. */
    bool (*on_collision)(void *,MarvelBodyPairItem *,MarvelBodyPairItem *,bool *accepted);
    bool (*has_collided)(void *,MarvelBodyPairItem *,MarvelBodyPairItem *);
    bool (*publish_owner_position)(void *,MarvelBodyPairItem *,MarvelRingPoint);
    bool (*cleanup_children)(void *,MarvelBodyPairItem *);
    bool (*warn_owner_not_in_scene_registry)(void *,MarvelBodyPairItem *);
    /* Backed by the same actual topology used by stock_body_links (not
     * duplicate arrays). Attach adds the child and sets its live parent. */
    bool (*linked_children_contains)(void *,MarvelBodyPairItem *,MarvelBodyPairItem *,bool *);
    bool (*attach_child)(void *,MarvelBodyPairItem *,MarvelBodyPairItem *);
    /* Pair setter is flag-only. TickLinks has a distinct operation that also
     * clears LinkDisplacement; do not use it here. */
    bool (*set_fallthrough_link_flag)(void *,MarvelBodyPairItem *);
    /* Receives dirty-body service after diagnostic warning if any.
     * No allocation, no simulation; reads remain live at next capture. */
    bool (*refresh_registration)(void *,MarvelBodyPairItem *);

} MarvelBodyPairOps;

/* Stock UpdateBodiesCache applied to the actual invalidated HashSet order;
 * registry/invalidations come from integration, never sorted by actor ID.
 * Accounts for the stock retained needs-test list on disable. */
bool marvel_stock_body_update_cache(MarvelBodyPairCache *,MarvelBodyPairItem *const *,size_t,
                                    const MarvelBodyPairOps *,void *);
/* InvalidateRigidBody: actual registry membership is from the owner's Scene
 * object list (not rendered visibility), not the enabled/register filter. */
bool marvel_stock_body_invalidate(MarvelStockPendingBodies *,MarvelBodyPairItem *,
                                  bool disable_invalidate,bool owner_found_in_scene_object_list,
                                  const MarvelBodyPairOps *,void *);
/* UpdateAttackCache's separate raw Add: takes a real main body (enabled
 * or disabled), bypasses direct-invalidation warning and disable gate. */
bool marvel_stock_body_enqueue_from_attack_cache(MarvelStockPendingBodies *,MarvelBodyPairItem *);
bool marvel_stock_body_drain(MarvelStockPendingBodies *,MarvelBodyPairCache *,
                             const MarvelBodyPairOps *,void *);
/* Call after first terrain and actual link phase, before second terrain.
 * Writes the canonical motion position and observes exact lazy quadrant from
 * the same displacement handle. One-way and attachment operations need live
 * link callbacks; never mutate cached list storage while visiting pairs. */
bool marvel_stock_body_pairs(const MarvelBodyPairCache *,const MarvelBodyPairOps *,void *,
                            MarvelBodyPairStats *);
#endif
