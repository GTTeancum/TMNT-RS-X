#ifndef MARVEL_STOCK_CONTACT_INGRESS_H
#define MARVEL_STOCK_CONTACT_INGRESS_H
#include "stock_shield_contacts.h"
#include <stdint.h>

typedef enum MarvelStockIngressPath {
    MARVEL_INGRESS_UNAFFECTED, MARVEL_INGRESS_BLOCK, MARVEL_INGRESS_PARRY,
    MARVEL_INGRESS_DODGE, MARVEL_INGRESS_HURT
} MarvelStockIngressPath;
typedef struct MarvelStockIngressContact {
    uintptr_t attacker,damage; /* actual cast handle, not authored attack ID */
    int attack_box,vulnerability_box;
    bool ordinary_local;
} MarvelStockIngressContact;
typedef struct MarvelStockIngressDamage {
    bool extended,used_for_grab,can_block,can_parry,shield_breaker;
    uint32_t properties;
} MarvelStockIngressDamage;
typedef struct MarvelStockIngressOps {
    void *ctx;
    bool (*clear_direct_apply_flag)(void *);
    bool (*should_ignore)(void *,uintptr_t,bool *);
    bool (*read_vulnerability_rect_first)(void *,int vulnerability_index);
    bool (*create_default_result)(void *,MarvelStockIngressContact,uintptr_t *);
    bool (*unaffected_result)(void *,uintptr_t *);
    bool (*set_last_attacker)(void *,uintptr_t);
    bool (*read_damage)(void *,uintptr_t,MarvelStockIngressDamage *);
    bool (*shield_contact_live)(void *,MarvelStockIngressContact,MarvelStockShieldContact *);
    bool (*is_successful_parry)(void *,bool *);
    bool (*is_successful_block)(void *,bool *);
    bool (*can_auto_block_and_type)(void *,MarvelStockIngressContact,bool *,unsigned *);
    bool (*add_hit_to_processed)(void *,uintptr_t);
    bool (*add_blocked_parried_or_dodged)(void *,uintptr_t,MarvelStockIngressPath);
    bool (*on_defense_reaction)(void *,uintptr_t damage,uintptr_t result,MarvelStockIngressPath);
    bool (*set_result_kind)(void *,uintptr_t,unsigned);
    bool (*mark_passed_through_shield)(void *,uintptr_t);
    bool (*set_pending_result)(void *,uintptr_t);
    bool (*process_immediate_defense_result)(void *,uintptr_t); /* local virtual(remote=false), never #33 */
    bool (*effective_damage)(void *,uintptr_t,float *);
    bool (*current_attack_invincible)(void *,bool *);
    bool (*register_hit)(void *);
    bool (*is_instant_ko_box)(void *,int,bool *);
    /* Actual InternalHurt: may return an unaffected result, but must still
     * run its local InternalProcessAttackResult and #33 even on a denied
     * numeric hurt. Keep true HP/reinforcement snapshots there. */
    bool (*internal_hurt_with_receipt)(void *,uintptr_t damage,uintptr_t result,bool instant_ko);
    bool (*attacker_outcome)(void *,MarvelStockIngressContact,uintptr_t);
} MarvelStockIngressOps;

/* Ordinary ApplyAttackBoxCollision or its distinct dodge sibling, AFTER the
 * real index filtering. Calling this is not geometric proof of the hit. */
bool marvel_stock_apply_confirmed_contact(const MarvelStockIngressOps *,MarvelStockIngressContact,
                                          bool dodge,MarvelStockIngressPath *);
#endif
