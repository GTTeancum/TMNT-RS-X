#ifndef MARVEL_STOCK_HIT_FREEZE_H
#define MARVEL_STOCK_HIT_FREEZE_H
#include <stdbool.h>
#include <stdint.h>

typedef struct MarvelStockFreezable {
    float timer,ignore_timer;
    bool just_started,waiting_for_frame,wants_replication;
} MarvelStockFreezable;
typedef struct MarvelStockFreezableOps {
    void *ctx;
    bool has_body;
    bool (*freeze_on_allowed_frames)(void *);
    bool (*current_frame_allows_freeze)(void *);
    void (*set_animator_paused)(void *,bool);
    void (*set_body_displacement_enabled)(void *,bool);
    bool (*can_replicate)(void *);
} MarvelStockFreezableOps;

/* Returns success of the C seam separately from the native StartFreeze
 * bool. That bool does not imply IsFrozen when the caller passed zero. */
bool marvel_stock_freeze_start(MarvelStockFreezable *,const MarvelStockFreezableOps *,
                               float seconds,bool force,int cheat_level,bool *native_started);
bool marvel_stock_freeze_stop(MarvelStockFreezable *,const MarvelStockFreezableOps *);
bool marvel_stock_freeze_reset(MarvelStockFreezable *,const MarvelStockFreezableOps *);
bool marvel_stock_freeze_tick(MarvelStockFreezable *,const MarvelStockFreezableOps *,float actor_dt);

typedef struct MarvelStockFreezeActor {
    MarvelStockFreezable *clock;
    const MarvelStockFreezableOps *ops;
    bool is_character,can_be_frozen;
    struct MarvelStockFreezeActor *synced_reaction_target;
    bool synchronized_attack_victim;
    struct MarvelStockFreezeActor *synced_thrown_instigator;
} MarvelStockFreezeActor;

/* Character.ApplyHitFreeze order. Victim may be ineligible while an
 * eligible instigator still freezes; secondary edges use forced starts. */
bool marvel_stock_apply_hit_freeze(MarvelStockFreezeActor *victim,MarvelStockFreezeActor *instigator,
                                   float damage_seconds,unsigned result_kind,
                                   bool has_resolved_parry_type,float parry_seconds,int cheat_level);
#endif
