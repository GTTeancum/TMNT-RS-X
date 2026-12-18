#ifndef MARVEL_EXTENSION_RECORDS_H
#define MARVEL_EXTENSION_RECORDS_H

#include <stdint.h>

/* Native semantic record declarations, not a dumpable C-struct wire ABI.
 * Loader decodes each fixed-width field before making these views available. */
typedef struct MarvelExtId { uint8_t bytes[16]; } MarvelExtId;
typedef struct MarvelExtText { uint32_t offset, length; } MarvelExtText;
typedef struct MarvelExtRows { uint32_t first, count; } MarvelExtRows;

enum MarvelExtObjectiveKind {
    MARVEL_EXT_OBJECTIVE_BREAKABLE_SPAWNER=1, MARVEL_EXT_OBJECTIVE_DRONE_DETECT=2,
    MARVEL_EXT_OBJECTIVE_PATH_SELECTION_UNSUPPORTED=3, MARVEL_EXT_OBJECTIVE_AVOID_ATTACK=4,
    MARVEL_EXT_OBJECTIVE_BREAKABLE_DEATH=5, MARVEL_EXT_OBJECTIVE_MULTI_HIT=6,
    MARVEL_EXT_OBJECTIVE_DEFEAT_ENEMIES=7, MARVEL_EXT_OBJECTIVE_SPECIAL_ATTACK=8,
    MARVEL_EXT_OBJECTIVE_TOSSED_IN_PIT=9, MARVEL_EXT_OBJECTIVE_PERFORM_HIT=10
};

typedef struct MarvelExtObjectiveStage {
    MarvelExtText stage_key;  /* source StageData.Name; exact not localized */
    int32_t source_stage_index;
    MarvelExtRows objectives; /* author's order, not TMNT's difficulty filter */
} MarvelExtObjectiveStage;

typedef struct MarvelExtAttackRef {
    MarvelExtId indexed, attack_stats_id; /* effective matcher uses second ID */
} MarvelExtAttackRef;

typedef struct MarvelExtObjective {
    uint32_t kind;
    MarvelExtId id;
    int32_t count;
    MarvelExtText reward_cube, title, completed, failed, updated;
    MarvelExtText attack_label, character, specific_section, target_scene;
    MarvelExtRows attacks, targets; /* tables of MarvelExtAttackRef and MarvelExtText */
} MarvelExtObjective;

enum MarvelExtSpawnOwnerKind {
    MARVEL_EXT_SPAWN_OWNER_INLINE_SCENE_ROW=1, MARVEL_EXT_SPAWN_OWNER_POOL_TEMPLATE_ROW=2
};

typedef struct MarvelExtSpawnOwner {
    uint32_t owner_kind;
    MarvelExtText source_container; /* original registered scene/pool content key */
    uint32_t source_row; /* original ordinal within that typed container */
    MarvelExtId authored_object_id; /* cross-check after native row resolution */
    MarvelExtRows recipes; /* original order in GUID table, zero count is allowed */
    uint32_t has_legacy_ref; /* only set from explicitly decoded owner field */
    MarvelExtId legacy_ref; /* keep separate until true Enemy.Init */
    MarvelExtId spawn_attack;
    uint32_t spawn_attack_ignore_move_to_start, spawn_attack_use_enemy_direction;
    MarvelExtText spawn_custom_animation;
} MarvelExtSpawnOwner;

/* Actions remain in authored order, including marker duplicates. A resolver
 * may find an actual zero-action record; it is different from no recipe. */
typedef struct MarvelExtSpawnRecipeIndex {
    MarvelExtId id;
    MarvelExtText name;
    MarvelExtRows actions;
} MarvelExtSpawnRecipeIndex;

enum MarvelExtSpawnActionKind {
    MARVEL_EXT_SPAWN_TRIGGER=1, MARVEL_EXT_SPAWN_PRIORITY=2,
    MARVEL_EXT_SPAWN_DISABLE_PHYSICS=3, MARVEL_EXT_SPAWN_ENABLE_PHYSICS=4,
    MARVEL_EXT_SPAWN_INVULNERABILITY=5, MARVEL_EXT_SPAWN_SET_POSITION=6,
    MARVEL_EXT_SPAWN_RANDOM_FRAME=7, MARVEL_EXT_SPAWN_DROP=8,
    MARVEL_EXT_SPAWN_ATTACK=9, MARVEL_EXT_SPAWN_PLAY_ANIMATION=10,
    MARVEL_EXT_SPAWN_PLAY_CUSTOM_ANIMATION=11, MARVEL_EXT_SPAWN_ANIMATION_SPEED=12,
    MARVEL_EXT_SPAWN_PAUSE_ANIMATION=13, MARVEL_EXT_SPAWN_RESUME_ANIMATION=14,
    MARVEL_EXT_SPAWN_WAIT_TIME=15, MARVEL_EXT_SPAWN_WAIT_ANIMATION=16,
    MARVEL_EXT_SPAWN_VISIBILITY=17, MARVEL_EXT_SPAWN_SHADOW_VISIBILITY=18,
    MARVEL_EXT_SPAWN_FACE_PLAYERS=19, MARVEL_EXT_SPAWN_JUMP=20,
    MARVEL_EXT_SPAWN_WAIT_JUMP=21, MARVEL_EXT_SPAWN_RUNIN=22,
    MARVEL_EXT_SPAWN_SHAKE=23, MARVEL_EXT_SPAWN_COLOR_SHIFT=24,
    MARVEL_EXT_SPAWN_DROP_ATTACK_ANTIC=25, MARVEL_EXT_SPAWN_DROP_ATTACK=26
};

/* Exact decoded IEEE-754 field bits. Runtime converts and validates values
 * per supported operation; prep does not clamp/normalize authored values. */
typedef uint32_t MarvelExtF32;
typedef struct MarvelExtSpawnColorStep {
    uint8_t rgba[4];
    MarvelExtF32 duration;
} MarvelExtSpawnColorStep;

typedef struct MarvelExtSpawnAction {
    uint32_t kind;
    union {
        MarvelExtText render_priority, animation;
        MarvelExtF32 invulnerability, animation_speed, wait_time, position[3];
        uint32_t shadow_visible;
        struct { uint32_t apply_to_shadow, visible; } visibility;
        struct {
            MarvelExtF32 additional_offset, offset[3];
            uint32_t align_with_target;
            int32_t position_mode;
        } attack;
        struct { MarvelExtF32 horizontal, vertical, speed; uint32_t end_at_peak; } jump;
        struct {
            MarvelExtText animation_override;
            uint32_t fly_in_from_top, force_walk_speed, is_fly_in, is_landing, is_walk;
            MarvelExtF32 gravity_acceleration, gravity_max_speed, offscreen_distance, distance;
        } run;
        struct {
            uint32_t can_rumble;
            MarvelExtF32 playback_duration, delay_initial, delay_repeat, duration, intensity[2];
        } shake;
        struct {
            uint32_t fire_and_forget;
            MarvelExtF32 frame_interval;
            int32_t mode;
            MarvelExtRows steps;
        } color_shift;
        struct {
            MarvelExtF32 duration, fx_duration, target_area[2];
            MarvelExtText ground_fx;
        } drop_antic;
        struct {
            uint32_t despawn_on_impact;
            MarvelExtText actor;
            MarvelExtAttackRef drop_attack, impact_attack;
            MarvelExtF32 impact_radius, speed;
        } drop_attack;
    } u;
} MarvelExtSpawnAction;

#endif
