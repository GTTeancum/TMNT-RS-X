#ifndef MARVEL_ARCADE_VAMPIRE_HEALTH_H
#define MARVEL_ARCADE_VAMPIRE_HEALTH_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    MARVEL_HEALTH_SKIP = 0,
    MARVEL_HEALTH_DELEGATE_RECOVERY,
    MARVEL_HEALTH_VAMPIRE_DRAIN
} MarvelArcadeHealthAction;

/* Supply the already admitted existing Player.Tick observation, after its
 * in-combat timer update. Active settings come from real Arcade profile;
 * the typed adapters are actual current and inactive reserve DamageTaker
 * health bindings, independently of whether actors have control. */
typedef struct {
    bool arcade_mode;
    int32_t active_vampire, active_no_refill;
    bool current_hero_and_character_present;
    int32_t current_hero_hp;
    bool in_combat, current_cutscene, doing_room_exit;
    bool current_typed_adapter, inactive_reserve_typed_adapter;
} MarvelArcadeHealthPhase;

typedef struct {
    MarvelArcadeHealthAction current, reserve;
} MarvelArcadeHealthPlan;

MarvelArcadeHealthPlan marvel_arcade_plan_health_tick(MarvelArcadeHealthPhase);

typedef struct {
    float hp_loss_tick_time;
    int32_t hp_loss;
} MarvelVampireDrainSettings;

typedef struct {
    void *context;
    bool (*read_hp)(void *, int32_t *);
    bool (*write_hp)(void *, int32_t); /* Actual retained PlayerHealthStat setter. */
} MarvelVampireHPBinding;

typedef enum {
    MARVEL_VAMPIRE_NO_PULSE = 0,
    MARVEL_VAMPIRE_PULSE_APPLIED,
    MARVEL_VAMPIRE_UNAVAILABLE,
    MARVEL_VAMPIRE_INCOMPLETE
} MarvelVampirePulseResult;

/* Invoke only on MARVEL_HEALTH_VAMPIRE_DRAIN. elapsed is the genuine
 * retained PlayerHealthStat sidecar field, not the player/seat/Survival
 * timer. Pass the actual tick delta; caller owns the admitted game phase. */
MarvelVampirePulseResult marvel_arcade_tick_vampire_drain(
    float *elapsed, float frame_dt, MarvelVampireDrainSettings,
    const MarvelVampireHPBinding *);

#endif
