#ifndef MARVEL_NATIVE_BUG_ATTACK_CORE_H
#define MARVEL_NATIVE_BUG_ATTACK_CORE_H
#include "stock_animation_catalog.h"
#include "bug_combo_continue.h"

typedef enum MarvelBugStrikeProfile {
    MARVEL_BUG_STRIKE_ATTACK1=1, MARVEL_BUG_STRIKE_ATTACK3, MARVEL_BUG_STRIKE_JUMP
} MarvelBugStrikeProfile;
typedef struct MarvelBugStrikeSpec {
    MarvelBugStrikeProfile kind;
    uintptr_t original_attack; /* handle to the exact resolved attack record */
    MarvelCookedBytes start,loop,recovery; /* real Normal AnimationGroup ID strings */
    unsigned loop_setting;
    float authored_loop_seconds;
    bool known_only_normal, hard_stop, keep_antic_speed, keep_combo_speed;
    bool vertical_antic,vertical_delivery;
    float homing_length,homing_radius;
    unsigned projectile_count;
} MarvelBugStrikeSpec;
typedef struct MarvelBugAttackCore {
    uintptr_t current_attack;
    unsigned phase,shot_index;
    uint32_t alternate_counter;
    bool started_moving,started_airborne,attack_armor;
    bool damage_info_present,loop_timer_present;
    float loop_timer;
} MarvelBugAttackCore;
typedef struct MarvelBugAttackStartObservation {
    bool local_authority,damage_authority,known_opening;
    bool moving,homing_requested,from_combo;
    unsigned data_index,starting_phase;
} MarvelBugAttackStartObservation;
typedef struct MarvelBugAttackCoreOps {
    bool (*clear_xy_speed_cap)(void *);
    bool (*clear_xy_speed)(void *);
    bool (*read_in_air)(void *,bool *);
    /* Must instantiate genuine per-cast DamageInfo/contact ledger; not reuse
     * a prior combo step merely because the same Attack1 record repeats. */
    bool (*generate_damage_info)(void *,uintptr_t);
    bool (*reset_damage_info)(void *);
    bool (*reset_mirrored_pushback)(void *);
    bool (*clear_attack_homing)(void *);
    /* Calls Enemy virtual PlayAttackAnimation, including signed jump motion
     * first, then real Animator.Play(...,false,1); frame-0 dispatch is inline.
     * Propagate actual name and resolved ID; never blindly pick clip zero. */
    bool (*play_enemy_attack)(void *,uintptr_t,MarvelCookedBytes,int32_t);
} MarvelBugAttackCoreOps;

bool marvel_bug_character_start(MarvelBugAttackCore *,const MarvelBugAttackCoreOps *,void *,
                                const MarvelStockAnimCatalog *,const MarvelBugStrikeSpec *,
                                MarvelBugAttackStartObservation);
bool marvel_bug_character_stop(MarvelBugAttackCore *,const MarvelBugAttackCoreOps *,void *,
                               bool continuing,bool keep_packet_data);
/* Owned startup, loop and fall art use no combat custom messages. Catalog
 * callbacks still emit audio at native frame-entry, and collision uses actual
 * active-box data independently of this phase. */
bool marvel_bug_strike_validate_catalog(const MarvelStockAnimCatalog *,const MarvelBugStrikeSpec *);

typedef struct MarvelBugComboClockView {
    unsigned step;
    bool actual_combo_entry,has_required_slot,local_authority,ordinary_opening;
    float movement_cooldown,authored_post_recovery_delay;
} MarvelBugComboClockView;
typedef struct MarvelBugComboClockOps {
    bool (*set_movement_cooldown)(void *,float);
    bool (*set_next_step)(void *,unsigned);
    bool (*read_projected_combo)(void *,unsigned,MarvelBugComboSample *);
    bool (*apply_source_lunge)(void *); /* existing bug_combo_lunge geometry */
    bool (*set_actual_attack_handle)(void *,unsigned);
    bool (*change_to_actual_melee)(void *); /* real same-state Exit/Enter */
    bool (*finish_terminal)(void *);
} MarvelBugComboClockOps;

/* Called from ordinary BaseStateAttack after Animator completion and after
 * clearing the interruption flag. Existing geometry and terminal callbacks
 * own ring body observations; this bridge never invents reach or timeout. */
bool marvel_bug_combo_finish(const MarvelBugComboClockOps *,void *,MarvelBugComboClockView);
#endif
