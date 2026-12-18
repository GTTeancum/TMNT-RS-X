#ifndef MARVEL_COOKED_ATTACK_LIST_H
#define MARVEL_COOKED_ATTACK_LIST_H
#include "cooked_scene_read.h"

typedef enum MarvelCookedAttackClass {
    MARVEL_ATTACK_PLAIN, MARVEL_ATTACK_MELEE, MARVEL_ATTACK_ENEMY,
    MARVEL_ATTACK_PLAYER, MARVEL_ATTACK_PROJECTILE
} MarvelCookedAttackClass;
typedef enum MarvelCookedAttackGroupIndex {
    MARVEL_ATTACK_AERIAL, MARVEL_ATTACK_AERIAL_ALT, MARVEL_ATTACK_MOVING,
    MARVEL_ATTACK_MOVING_ALT, MARVEL_ATTACK_NORMAL, MARVEL_ATTACK_NORMAL_ALT,
    MARVEL_ATTACK_GROUP_COUNT
} MarvelCookedAttackGroupIndex;
typedef struct MarvelCookedAttackGroup {
    MarvelCookedBytes loop,recovery,start;
    float loop_seconds;
    int32_t repeat_count,loop_setting;
} MarvelCookedAttackGroup;
typedef struct MarvelCookedAttackReference {
    MarvelCookedGuid indexed,id;
} MarvelCookedAttackReference;
typedef struct MarvelCookedProjectileStep {
    float direction[3],offset[3];
    MarvelCookedGuid indexed,id,derived_id;
    int32_t range_adjustment;
} MarvelCookedProjectileStep;
typedef struct MarvelCookedAttackRow {
    MarvelCookedAttackClass kind;
    MarvelCookedGuid id;
    MarvelCookedBytes name;
    int32_t attacker_effect,damage_properties,energy_drain,hit_direction,multi_hit_count,reaction;
    float attacker_hspeed_on_hit,attacker_vimpulse_on_hit;
    float shake_seconds,shake_xy[2],cosmic_hold_seconds;
    float damage,damage_player,depth[2],multi_hit_delay;
    MarvelCookedBytes damage_type_indexed,damage_type,knockdown_type_indexed,knockdown_type;
    bool grab_detection,multi_hit_boss_only,multi_hit_infinite;

    /* Present for the three typed melee classes. */
    MarvelCookedAttackGroup group[MARVEL_ATTACK_GROUP_COUNT];
    float vertical_gravity_factor,vertical_antic_speed;
    bool enable_vertical_antic,enable_vertical_delivery,reach_adds_projectile,reach_override_enabled;
    int32_t reach_rect[4];
    bool bypass_ground_for_displacement,stop_displacement_on_impact,displace_while_stationary;
    bool hard_stop_on_start,keep_antic_speed,keep_speed_if_combo;
    float homing_length,homing_radius,horizontal_impulse[2],vertical_impulse[2];
    MarvelCookedBytes projectile_steps; /* exact bounded element payload, no count prefix */
    size_t projectile_count;

    union {
        struct { bool can_initiate_grab,retarget,face; float minimum_grab_seconds; } enemy;
        struct { int32_t ammo,energy; bool cancelable,jump_cancelable; float vacuum_force,vacuum_radius; } player;
        struct {
            float acceleration[3],gravity_factor,max_speed[3],speed[3];
            bool apply_game_gravity,can_friendly_fire,can_hurt_owner,direction_from_max_speed,reuse_damage_id;
            MarvelCookedBytes path;
            int32_t pool_size,reach;
        } projectile;
    } tail;
} MarvelCookedAttackRow;

typedef struct MarvelCookedAttackLookup {
    MarvelCookedGuid id;
    MarvelCookedAttackClass required_class;
} MarvelCookedAttackLookup;

/* Parses the entire cooked table in declared row order. Five content classes
 * and the owned typed projectile step reference are consumed field-by-field.
 * No search/prefix heuristics and no owned IDs embedded in the executable.
 * The same buffers must not alias. On false discard all output, including
 * otherwise resolved rows written before a malformed/unsupported later row. */
bool marvel_cooked_attack_list_find(MarvelCookedBytes,const MarvelCookedAttackLookup *,
                                   size_t count,MarvelCookedAttackRow *);
bool marvel_cooked_attack_list_validate(MarvelCookedBytes);
/* Parse exactly the next typed CharacterAttackInfo at a validated actor
 * reader position; supplied source ID (not the debug name) does the lookup. */
bool marvel_cooked_character_attack_ref(MarvelCookedReader *,MarvelCookedAttackReference *);
/* Read one typed projectile child; use a cursor bounded to row.projectile_steps. */
bool marvel_cooked_attack_projectile_step(MarvelCookedReader *,MarvelCookedProjectileStep *);
#endif
