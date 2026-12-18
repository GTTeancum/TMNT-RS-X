#ifndef MARVEL_STOCK_RECEIVER_HIT_H
#define MARVEL_STOCK_RECEIVER_HIT_H

#include "cooked_gameplay_rules.h"
#include "native_hit_reaction.h"
#include "stock_attack_outcome.h"
#include "stock_hurt_virtual.h"
#include "stock_receiver_fsm.h"
#include "stock_player_receiver_fsm.h"

typedef enum MarvelStockReceiverKind {
    MARVEL_RECEIVER_PLAYER, MARVEL_RECEIVER_BUG, MARVEL_RECEIVER_GARBAGE_002
} MarvelStockReceiverKind;
typedef struct MarvelStockReceiverView {
    MarvelStockDamageNumbers damage_observations;
    MarvelRingPoint normal;
    unsigned state;
    bool authority,unsupported_rule,can_die,has_armor_no_ko,attack_effect_is_3,can_be_armored;
    bool on_ground,currently_armored,in_ko_state,in_knockdown,is_ko,flying;
    bool can_knockdown,bug_kd_on_ko,bug_can_reenter_ko,has_grab_target,in_grab_reaction;
    bool passed_through_shield,already_staggered,fsm_changed;
    int knockdown_threshold;
} MarvelStockReceiverView;

typedef struct MarvelStockReceiverOps {
    void *ctx;
    bool (*read_live)(void *,uintptr_t result,MarvelStockReceiverView *);
    bool (*read_cast)(void *,uintptr_t,const MarvelStockGeneratedDamage **);
    bool (*set_original_hide_value)(void *,uintptr_t damage);
    /* Source only rewrites H/V impulses on the local original/clone used by
     * InternalHurt. The original AttackResult still points at its original
     * cast when clone==true. Do not overwrite bounce offsets/factors. */
    bool (*set_rapid_hit_launch)(void *,uintptr_t cast, bool private_clone,
                                const MarvelCookedKnockdownType *);
    bool (*stamp_numeric_result)(void *,uintptr_t result,const MarvelOrdinaryHitResult *);
    bool (*set_pending_result)(void *,uintptr_t);
    bool (*apply_character_base_result)(void *,uintptr_t);
    bool (*player_stop_special_hold)(void *);
    bool (*player_stop_grab_after_change)(void *); /* real StopGrab(true) */
    bool (*bug_interrupt_spawn)(void *);
    bool (*bug_hit_achievements)(void *,uintptr_t);
    bool (*bug_defeat_achievements)(void *,uintptr_t);
    bool (*bug_register_grudge_hit)(void *);
    bool (*try_stagger)(void *,bool *started);
    bool (*start_bug_normal_hit_in_state17)(void *,uintptr_t);
    bool (*instant_nonfatal_armor_reaction)(void *,unsigned,uintptr_t); /* existing common hit-freeze clock */
    bool (*read_extra_live)(void *,int32_t *hp,bool *dead,MarvelRingPoint *position,bool *flip);
    bool (*send_local_33)(void *,uintptr_t,MarvelStockAttackExtra,bool urgent,bool immediate);
} MarvelStockReceiverOps;

typedef struct MarvelStockReceiver {
    const MarvelCookedRules *rules;
    MarvelStockHurtHealth *health; /* actual live NPC or currently selected hero slot */
    MarvelQuickHits *quick;
    MarvelStockReceiverKind kind;
    unsigned difficulty;
    MarvelStockPlayerHurtOps player;
    MarvelStockEnemyHurtOps npc; /* used by Bug and Garbage; Garbage never sends challenge 34 */
    MarvelStockReceiverFsm *reaction_fsm; /* Bug/Garbage canonical native transitions */
    MarvelStockPlayerReceiverFsm *player_fsm; /* one actor FSM; no diagnostic state machine */
    MarvelStockReceiverOps ops;
} MarvelStockReceiver;

/* These hooks compose with stock_contact_ingress. RegisterHit is called once
 * earlier when its real positive-float gate passes, NEVER inside InternalHurt. */
bool marvel_stock_receiver_register_hit(MarvelStockReceiver *,float effective_damage);
bool marvel_stock_receiver_effective(MarvelStockReceiver *,uintptr_t cast,uintptr_t result,float *);
/* Apply exactly once to the live HP slot, then dispatch the typed response and
 * actual broadcast #33. Called after ordinary cast is already processed. */
bool marvel_stock_receiver_internal_hurt(MarvelStockReceiver *,uintptr_t cast,uintptr_t result,
                                         bool instant_ko_box);
#endif
