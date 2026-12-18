#ifndef MARVEL_OPENING_SCENE_H
#define MARVEL_OPENING_SCENE_H
#include <stdbool.h>
#include <stdint.h>

/* Isolated native first Story encounter. All coordinates are scene world
 * coordinates; renderer/pad mappings and sidecar decoding are separate.
 * This contract keeps one authoritative simulation and one tick clock. */
enum OpeningRow {
    OPENING_ROW_NONE=-1, OPENING_ROW_INTRO=0, OPENING_ROW_CROWD=1,
    OPENING_ROW_WALL_BUG=2, OPENING_ROW_TROUBLE=3,
    OPENING_ROW_FIRST_DROP=4, OPENING_ROW_SECOND_DROP=6,
    OPENING_ROW_BOUNCE=8, OPENING_ROW_FIRST_HOP=12, OPENING_ROW_FINAL_HOP=13,
    OPENING_ROW_DONE=14
};

enum OpeningTransition {
    OPENING_BLOCK_ACQUIRED = 1u << 0,
    OPENING_CUTSCENE_CLEAR = 1u << 1,
    OPENING_ISSUED_WALL_TRIGGER = 1u << 2,
    OPENING_COMBAT_ENTERED = 1u << 3,
    OPENING_WAVE_CLEARED_BY_KO = 1u << 4,
    OPENING_GROUNDED_KO = 1u << 5,
    OPENING_PASSIVE_VO1 = 1u << 6,
    OPENING_PASSIVE_VO2 = 1u << 7,
    OPENING_ISSUED_FIRST_DROP = 1u << 8,
    OPENING_ISSUED_SECOND_DROP = 1u << 9,
    OPENING_ADVANCED_ON_TIMEOUT = 1u << 10,
    OPENING_FIRST_DROP_ENTERED = 1u << 11,
    OPENING_SECOND_DROP_ENTERED = 1u << 12,
    OPENING_ISSUED_BOUNCE = 1u << 13,
    OPENING_ISSUED_FIRST_HOP = 1u << 14,
    OPENING_ISSUED_FINAL_HOP = 1u << 15,
    OPENING_BLOCK_DONE = 1u << 16,
    OPENING_CAMERA_RELEASED = 1u << 17
};

typedef struct OpeningVec3 { float x,y,z; } OpeningVec3;

typedef struct OpeningAuthored {
    OpeningVec3 player_spawn, player_intro_destination, wall_bug_origin;
    float solo_walk_rate, solo_walk_acceleration;
    float wall_launch_speed, wall_horizontal, wall_vertical;
    uint16_t player_max_hp, bug_max_hp, light_damage;
    float camera_intro_seconds, player_intro_seconds;
    float intro_wait_seconds[6];
} OpeningAuthored;

typedef struct OpeningInput {
    int8_t horizontal, vertical;
    bool attack_pressed, attack_held;
} OpeningInput;

enum OpeningPose {
    OPENING_POSE_IDLE, OPENING_POSE_ATTACK, OPENING_POSE_HURT,
    OPENING_POSE_WALL_SPAWN, OPENING_POSE_WALL_FALL,
    OPENING_POSE_JUMP_UP, OPENING_POSE_JUMP_APEX, OPENING_POSE_JUMP_DOWN,
    OPENING_POSE_LAND, OPENING_POSE_KO_ASCEND, OPENING_POSE_KO_DESCEND,
    OPENING_POSE_KO_BOUNCE, OPENING_POSE_DOWN, OPENING_POSE_BLOCK
};
enum { OPENING_FOE_LIMIT=6 };
typedef struct OpeningFoeWitness {
    unsigned identity; /* 2 wall, 3 first drop, 4 second drop */
    OpeningVec3 position;
    unsigned frame, spawn_landings;
    enum OpeningPose pose;
    uint16_t hp;
    bool active, visible, blocks, grounded, entered, ko_down, face_left, playfield_restored;
} OpeningFoeWitness;
typedef struct OpeningWitness {
    uint32_t tick;
    enum OpeningRow row;
    uint32_t transitions; /* OpeningTransition bitset: same-tick events can coexist. */
    bool camera_block_owned, player_has_control, bug_is_blocking, bug_grounded;
    bool landed, hit_frozen, player_hit, bug_hit, bug_ko, camera_released;
    bool hero_attacking, bug_attacking;
    bool hero_spawned, bug_visible, hero_face_left, bug_face_left;
    bool ko_grounded, ko_bounced;
    enum OpeningPose hero_pose,bug_pose;
    float wave_remaining;
    uint16_t player_hp, bug_hp;
    uint8_t blocker_count, hero_attack_frame, bug_attack_frame;
    OpeningVec3 hero, bug;
    unsigned accepted_hit_mask; /* bit i marks a target foe actually hurt this tick */
    unsigned guarded_hit_mask;  /* valid shield consumed an attack without HP loss */
    unsigned incoming_hit_mask; /* bit i marks a foe that actually hurt the hero */
    bool passive_started, passive_done;
    OpeningFoeWitness foes[OPENING_FOE_LIMIT];
} OpeningWitness;

#endif
