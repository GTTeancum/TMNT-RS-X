#ifndef MARVEL_STOCK_CHARACTER_CLOCK_H
#define MARVEL_STOCK_CHARACTER_CLOCK_H
#include "native_hit_reaction.h"
#include "stock_hit_freeze.h"

typedef enum MarvelStockCharacterPhase {
    MSC_FSM_PRE,MSC_COMPONENTS_PRE,
    MSC_SHADOW_VISIBILITY,MSC_DRAIN_DELAYED_MESSAGES,MSC_CAPTURE_PRIOR_GROUND,
    MSC_TRAIL_UNFROZEN,MSC_TINTED_FLASH,MSC_EQUIPMENT_TICK,
    MSC_COMPONENTS_TICK,MSC_ANIMATOR_TICK,MSC_ANIMATOR_FINISHED,
    MSC_HIT_HISTORY_TICK,MSC_FSM_TICK,MSC_IGNORE_BODY_REPLICATED_ENABLED,
    MSC_HEALTH_TICK,MSC_PUSHBACK_TICK,MSC_SHAKE_TICK,MSC_SHADOW_TICK,
    MSC_EQUIPMENT_SHADOW_TICK,MSC_STATUS_TICK,MSC_TURNAROUND_TO_IDLE,MSC_REPAIR_ARMOR,
    MSC_GAME_OBJECT_POST,MSC_FSM_POST,MSC_POSITION_FROM_BODY,
    MSC_OVERLAY_FACING,MSC_EQUIPMENT_FACING,MSC_VALIDATE_GRAB,MSC_AUTHORED_STEP_HOP,
    MSC_CLEAR_THROW_INSTIGATOR_UNLESS_THROWN,MSC_COMPONENTS_POST,MSC_SHADOW_POST
} MarvelStockCharacterPhase;
typedef struct MarvelStockCharacterClock {
    void *actor;
    bool (*phase)(void *,MarvelStockCharacterPhase,float);
    bool (*animator_finished)(void *);
    MarvelStockFreezable *freeze;
    const MarvelStockFreezableOps *freeze_ops;
    MarvelQuickHits *quick;
    MarvelSoloBody *body; /* can be absent */
} MarvelStockCharacterClock;

/* These are the Character base portions. Derived callbacks own their
 * entries before/after base, and the active layer invokes phases in world
 * order. The scene FreezeFrame pass is separate, never call these from it. */
bool marvel_stock_character_pre(const MarvelStockCharacterClock *,float);
bool marvel_stock_character_tick(const MarvelStockCharacterClock *,float);
bool marvel_stock_character_post(const MarvelStockCharacterClock *,float);
#endif
