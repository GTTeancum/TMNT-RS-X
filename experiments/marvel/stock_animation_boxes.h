#ifndef MARVEL_STOCK_ANIMATION_BOXES_H
#define MARVEL_STOCK_ANIMATION_BOXES_H
#include "stock_animation_catalog.h"
#include "stock_attack_pass.h"

typedef enum MarvelStockFrameBoxKind {
    MARVEL_FRAME_BOX_NORMAL=0,MARVEL_FRAME_BOX_SHIELD=2,MARVEL_FRAME_BOX_BODY_SHIELD=4,
    MARVEL_FRAME_BOX_BODY_ATTACK=8,MARVEL_FRAME_BOX_GRAB=16,
    MARVEL_FRAME_BOX_DODGE=32,MARVEL_FRAME_BOX_INSTANT_KO=64
} MarvelStockFrameBoxKind;
typedef struct MarvelStockLiveAnimatorView {
    const MarvelStockAnimCatalog *catalog;
    const MarvelStockAnimator *animator;
    MarvelStockBoxTransform transform;
} MarvelStockLiveAnimatorView;

typedef enum MarvelStockBoxOwnerKind { MARVEL_BOX_PLAYER,MARVEL_BOX_ENEMY } MarvelStockBoxOwnerKind;
typedef struct MarvelStockCharacterBoxes {
    MarvelStockLiveAnimatorView main,overlay;
    bool equipment_present,equipment_visible,equipment_vulnerable;
    bool can_do_damage,can_currently_do_damage,thrown_by_opponent;
    bool death_explosion_body_attack_in_ko;
    uintptr_t normal_damage,body_damage,grab_damage;
    MarvelStockDepth normal_depth,body_depth,grab_depth,vulnerability_depth;
    MarvelStockBoxOwnerKind owner_kind;
} MarvelStockCharacterBoxes;

typedef struct MarvelStockAuthoredBox {
    MarvelStockRect rect;
    MarvelCookedBytes name;
    MarvelStockFrameBoxKind kind;
    unsigned target_flags;
    bool exists;
} MarvelStockAuthoredBox;

size_t marvel_stock_animation_box_count(const MarvelStockCharacterBoxes *,bool attack);
bool marvel_stock_animation_box(const MarvelStockCharacterBoxes *,bool attack,size_t index,MarvelStockAuthoredBox *);
bool marvel_stock_animation_live_attack(const MarvelStockCharacterBoxes *,size_t index,
                                         MarvelLiveAttackBox *,MarvelStockDepth *local_depth);
#endif
