#ifndef MARVEL_COOKED_GAME_SETTINGS_H
#define MARVEL_COOKED_GAME_SETTINGS_H
#include "cooked_scene_read.h"

typedef struct MarvelCookedImpulse {
    float speed, deceleration;
} MarvelCookedImpulse;

typedef struct MarvelCookedDamageType {
    MarvelCookedBytes name, burning_fx, cosmic_hold_fx, slowed_fx;
    int32_t burning_fx_pool, cosmic_hold_fx_pool, slowed_fx_pool, elemental;
    bool can_be_blocked, can_be_parried, can_inflict_cosmic_hold, can_inflict_slowed;
    bool can_ko, can_slow_color_flash, does_knockdown, is_heavy_hit, is_shield_breaker;
    float freeze_duration, hurt_duration, hurt_duration_from_enemy, slowed_duration;
    MarvelCookedImpulse pushback;
} MarvelCookedDamageType;

typedef struct MarvelCookedKnockdownType {
    MarvelCookedBytes name;
    bool is_thrown;
    float ground_bounce_factor, vertical_reposition_height;
    MarvelCookedImpulse ground_horizontal_override, ground_vertical_override;
    MarvelCookedImpulse horizontal, vertical;
} MarvelCookedKnockdownType;

typedef struct MarvelCookedDifficultyF32 { float easy, normal, hard; } MarvelCookedDifficultyF32;
typedef struct MarvelCookedDifficultyI32 { int32_t easy, normal, hard; } MarvelCookedDifficultyI32;
typedef struct MarvelCookedGlobalRect { int32_t x,y,w,h; } MarvelCookedGlobalRect;

typedef struct MarvelCookedStage01Globals {
    MarvelCookedBytes first_stage, player_default_template, ko_fallen_hero_path;
    /* All source reads, in assignment order; final [1] is effective ID. */
    MarvelCookedBytes player_fallback_knockdown_id[2];
    float gravity_acceleration, gravity_max_speed, jump_gravity_acceleration;
    float jump_impulse, jump_move_acceleration, jump_peak_required_speed;
    float default_attack_depth[2], default_vulnerability_depth[2], default_hurt_duration;
    MarvelCookedImpulse default_pushback;
    float attack_rising_input_buffer, input_back_buffer, in_combat_timer, combo_expiration_time;
    float getup_invulnerability_duration, respawn_invulnerability_duration;
    float quick_hit_window, ko_duration_single, ko_duration_multi;
    float death_blink_duration, death_blink_interval, damage_critical_multiplier, damage_resist_multiplier;
    float dodge_acceleration, dodge_deceleration, dodge_speed, dodge_perfect_window;
    float move_speed_reversing, sprint_deceleration, sprint_minimum_duration, sprint_max_vertical_speed;
    float sprint_analog_double_tap, sprint_analog_flick, sprint_digital_double_tap, super_jump_impulse_sprint;
    float token_player_low_hp_cooldown, token_player_med_hp_cooldown;
    float token_player_high_hp_cooldown, token_player_max_hp_cooldown;
    float slot_close_offset, slot_medium_offset, slot_far_offset, wait_slot_offset[2];
    float buzz_min_dist_other_slots, buzz_min_dist_owner;
    MarvelCookedGlobalRect buzz_area;
    MarvelCookedDifficultyF32 damage_multiplier, token_base_cooldown, block_parry_window, hp_refill_tick_time;
    MarvelCookedDifficultyI32 combat_ring_attack_slots, combat_ring_tokens, arcade_continue_count;
    int32_t starting_hp, starting_lives, starting_energy_bars, max_energy_bars, max_heroes_per_seat;
    int32_t quick_hit_count, hero_swap_cost;
    size_t damage_count, knockdown_count;
} MarvelCookedStage01Globals;

typedef enum MarvelCookedGlobalKind {
    MARVEL_GLOBAL_BOOL, MARVEL_GLOBAL_U8, MARVEL_GLOBAL_I32, MARVEL_GLOBAL_F32,
    MARVEL_GLOBAL_STRING, MARVEL_GLOBAL_GUID, MARVEL_GLOBAL_RGBA,
    MARVEL_GLOBAL_RANGE, MARVEL_GLOBAL_VECTOR, MARVEL_GLOBAL_RECT, MARVEL_GLOBAL_IMPULSE,
    MARVEL_GLOBAL_DIFFICULTY_I32, MARVEL_GLOBAL_DIFFICULTY_F32, MARVEL_GLOBAL_LIST_COUNT
} MarvelCookedGlobalKind;

typedef struct MarvelCookedGlobalField {
    const char *owner, *name;
    const char *list; /* NULL for root scalar/count; otherwise parent list property */
    size_t index, width;
    MarvelCookedGlobalKind kind;
    MarvelCookedBytes wire_type; /* only populated for a typed ID field */
    union {
        bool flag;
        uint8_t u8, rgba[4];
        int32_t ints[4];
        float floats[3];
        MarvelCookedBytes text[2];
        MarvelCookedGuid guid[2];
        size_t count;
    } u;
} MarvelCookedGlobalField;

typedef struct MarvelCookedGameSettingsOps {
    void *ctx;
    bool (*field)(void *,const MarvelCookedGlobalField *);
    bool (*damage)(void *,size_t,const MarvelCookedDamageType *);
    bool (*knockdown)(void *,size_t,const MarvelCookedKnockdownType *);
} MarvelCookedGameSettingsOps;

typedef enum MarvelCookedGameSettingsResult {
    MARVEL_GAME_SETTINGS_OK, MARVEL_GAME_SETTINGS_MALFORMED,
    MARVEL_GAME_SETTINGS_UNSUPPORTED, MARVEL_GAME_SETTINGS_REJECTED
} MarvelCookedGameSettingsResult;
typedef struct MarvelCookedGameSettingsIssue {
    size_t at;
    MarvelCookedBytes unsupported_tag; /* present for MARVEL_GAME_SETTINGS_UNSUPPORTED only */
} MarvelCookedGameSettingsIssue;

/* Read complete decompressed GameSettings.zpbn bytes from offset zero.
 * Populates out only on exact EOF. Optional visitor callbacks stage their own
 * updates and discard them on any error. All Bytes views borrow the input.
 * Damage/knockdown records are emitted through their typed callbacks; generic
 * visitor receives both list counts and all other root/nested fields. */
MarvelCookedGameSettingsResult marvel_cooked_game_settings_read(
    MarvelCookedBytes,const MarvelCookedGameSettingsOps *,MarvelCookedStage01Globals *,
    MarvelCookedGameSettingsIssue *);

#endif
