#ifndef MARVEL_STOCK_SCENE_CONTACT_BIND_H
#define MARVEL_STOCK_SCENE_CONTACT_BIND_H
#include "stock_animation_boxes.h"
#include "stock_shield_contacts.h"
#include "stock_body_pairs.h"

typedef struct MarvelStockContactActor {
    MarvelStockCharacterBoxes boxes;
    float world_x,world_y,x_speed;
    float attack_range_x,attack_range_y,vulnerability_range_x,vulnerability_range_y;
    unsigned vulnerability_flags,attack_default_flags;
    bool authority,has_dynamic_boxes;
    bool active,should_process,skip_vulnerability;
    bool facing_right,grounded,animated,character,has_body_shield;
    MarvelStockShieldSetup shield_setup;
} MarvelStockContactActor;
typedef struct MarvelStockContactBind {
    void *world;
    MarvelStockPendingBodies *next_physical_pending;
    bool (*actual_main_body)(void *,MarvelAttackActor,MarvelBodyPairItem **);
    bool (*actor_view)(void *,MarvelAttackActor,MarvelStockContactActor *);
    bool (*normal_contact_attacker_hook)(void *,MarvelAttackActor,MarvelAttackActor,int *,size_t *,size_t);
    bool (*source_damage_owner)(void *,uintptr_t,MarvelAttackActor *owner,bool *extended);
    bool (*victim_apply_normal)(void *,MarvelAttackActor defender,MarvelAttackActor attacker,
                               unsigned attack_index,int defender_index,uintptr_t actual_damage,
                               MarvelStockAuthoredBox latest_vulnerability,
                               uintptr_t *actual_result);
    bool (*attacker_result)(void *,MarvelAttackActor,uintptr_t actual_result,unsigned attack_index,int defender_index);
    bool (*victim_apply_dodge)(void *,MarvelAttackActor defender,MarvelAttackActor attacker,
                              unsigned attack_index,uintptr_t actual_damage,int defender_index);
} MarvelStockContactBind;

/* Installs stock 3D live geometry/filtering and distinction between normal
 * and dodge collision. Source damage objects/actor/state effects are owned
 * by the native runtime. Pass this binding as MarvelStockAttackOps ctx. */
bool marvel_stock_scene_contact_ops(const MarvelStockContactBind *,MarvelStockAttackOps *);
bool marvel_stock_scene_contact_drain(MarvelStockContactBind *,MarvelStockAttackDrainOps *);
#endif
