#ifndef MARVEL_NATIVE_PLAYER_DEFENSE_H
#define MARVEL_NATIVE_PLAYER_DEFENSE_H

#include "player_light_gate.h"
#include "solo_body_contact.h"
#include "stock_hit_freeze.h"
#include "stock_shield_contacts.h"

typedef enum MarvelDefenseState {
    MARVEL_DEFENSE_NONE=0,MARVEL_DEFENSE_DODGE=34,MARVEL_DEFENSE_BLOCK=35,MARVEL_DEFENSE_PARRY=36
} MarvelDefenseState;
typedef enum MarvelDefenseClip {
    MARVEL_DEFENSE_OTHER_CLIP,MARVEL_DEFENSE_DODGE_CLIP,MARVEL_DEFENSE_BLOCK_START,
    MARVEL_DEFENSE_BLOCK_LOOP,MARVEL_DEFENSE_PARRY_CLIP
} MarvelDefenseClip;
typedef enum MarvelDefenseContactResult {
    MARVEL_DEFENSE_CONTACT_NONE,MARVEL_DEFENSE_CONTACT_BLOCK=4,MARVEL_DEFENSE_CONTACT_PARRY=5,
    MARVEL_DEFENSE_CONTACT_DODGE=9,MARVEL_DEFENSE_CONTACT_SHIELD_PASS=10
} MarvelDefenseContactResult;
typedef struct MarvelDefenseResolvedAttack {
    bool authored;
    uintptr_t identity;
    unsigned energy_cost;
} MarvelDefenseResolvedAttack;
typedef struct MarvelDefenseConfig {
    unsigned defense_kind; /* owned CharacterInfo Defense; Spider-Man 0 */
    float dodge_speed,dodge_accel,dodge_decel,perfect_window,parry_window;
    float parry_range,parry_shove,parry_decel;
    MarvelStockShieldSetup shield_setup;
    MarvelDefenseResolvedAttack tackle;
    unsigned parry_attack_count;
    bool spider_passive,is_ordinary_local_profile;
} MarvelDefenseConfig;
typedef struct MarvelDefenseFrame {
    MarvelPlayerAttackGate attack;
    bool grounded,flying,grab_target,in_grab,in_rising_attack;
    bool active_hero_object,defense_level,turning_around,direction_present;
    bool current_attack_cancelable,current_attack_exists;
    unsigned current_attack_phase;
    bool animator_finished,visible_on_screen;
    int horizontal_value;
    float direction_x,direction_y,walk_accel,run_speed,gravity_accel,gravity_cap;
    MarvelDefenseClip clip;
} MarvelDefenseFrame;
typedef enum MarvelDefenseEvent {
    MARVEL_DEF_EVENT_STATE,MARVEL_DEF_EVENT_CLIP,MARVEL_DEF_EVENT_FLIP,
    MARVEL_DEF_EVENT_COUNT_DODGE,MARVEL_DEF_EVENT_CLEAR_HOMING,MARVEL_DEF_EVENT_PIT_GUARD,
    MARVEL_DEF_EVENT_SPRINT_SAMPLE,MARVEL_DEF_EVENT_SPRINT_UPDATE,
    MARVEL_DEF_EVENT_SHOULD_JUMP,MARVEL_DEF_EVENT_CHECK_SPRINT,MARVEL_DEF_EVENT_SELECT_MOVEMENT,
    MARVEL_DEF_EVENT_BASE_ATTACK,MARVEL_DEF_EVENT_CHECK_POWER,MARVEL_DEF_EVENT_CHECK_SPECIAL,
    MARVEL_DEF_EVENT_SET_CURRENT_ATTACK,MARVEL_DEF_EVENT_PARRY_ENGAGE_SOUND,
    MARVEL_DEF_EVENT_SET_SWAP_TARGET,MARVEL_DEF_EVENT_PARRY_CONTACT_AUDIO_SHAKE,
    MARVEL_DEF_EVENT_BLOCK_CONTACT_SHOVE,MARVEL_DEF_EVENT_SET_AMMO_MAX,
    MARVEL_DEF_EVENT_PASSIVE_MESSAGE_42,MARVEL_DEF_EVENT_PLAY_INSTANT_PASSIVE
} MarvelDefenseEvent;
typedef struct MarvelDefenseEnemyProbe {
    uintptr_t actor;
    MarvelRingPoint p;
    bool active,dead,visible,can_hurt,entered_combat;
} MarvelDefenseEnemyProbe;
typedef struct MarvelDefenseOps {
    void *ctx;
    bool (*event)(void *,MarvelDefenseEvent,int,uintptr_t,float);
    bool (*read_live_parry_frame)(void *,MarvelDefenseFrame *);
    bool (*resolve_parry_attack)(void *,unsigned,MarvelDefenseResolvedAttack *);
    size_t (*enemy_count)(void *);
    bool (*enemy_at)(void *,size_t,MarvelDefenseEnemyProbe *);
    bool (*start_stagger)(void *,uintptr_t);
    void (*parry_push)(void *,uintptr_t,MarvelRingPoint,float,float);
    MarvelPlayerConsumeEnergy try_consume;
    MarvelStockFreezable *freeze; /* shared existing clock, not advanced here */
} MarvelDefenseOps;
typedef struct MarvelDefense {
    MarvelDefenseConfig cfg;
    MarvelDefenseOps ops;
    MarvelDefenseState state;
    unsigned attack_step;
    float block_elapsed,dodge_elapsed;
    bool move_landed,tackle_requested;
} MarvelDefense;

bool marvel_defense_init(MarvelDefense *,MarvelDefenseConfig,MarvelDefenseOps);
/* Call order is important: these two predicates can consume bank 4; bank 5 is
 * tested first and not consumed. Root owns all real UpdateBackBuffers calls. */
bool marvel_defense_should_begin(MarvelDefenseFrame,float team_swap_ttl,float *defense_ttl);
bool marvel_defense_is_perfect(MarvelDefense *,MarvelDefenseFrame,float team_swap_ttl,float *defense_ttl);
bool marvel_defense_is_successful_parry(MarvelDefense *,MarvelDefenseFrame,float team_swap_ttl,float *defense_ttl);
/* Called only after real ordinary state visits ShouldDodgeBlockParry; sprite
 * facing and current body are live. State notice handles actual old-state
 * exit and synchronizes the new state, but must not duplicate Enter here.
 * State callback sees the private old phase until it returns; call
 * marvel_defense_exit once in the old phase (also for Parry -> Parry). */
bool marvel_defense_begin(MarvelDefense *,MarvelSoloBody *,MarvelDefenseFrame);
/* The actual CombatReactionAnimationMessageData.Landed event, not a clock. */
void marvel_defense_anim_landed(MarvelDefense *,MarvelSoloBody *);
bool marvel_defense_tick(MarvelDefense *,MarvelSoloBody *,MarvelDefenseFrame,float dt,
                          float *actor_local_timer,float team_swap_ttl,float *attack_ttl);
void marvel_defense_post_tick(MarvelDefense *,float dt,MarvelDefenseFrame);
void marvel_defense_exit(MarvelDefense *,float dt,MarvelDefenseFrame);

/* Called with real AttackBox intersection contact(s). The ordered shield
 * list callback belongs to the existing stock module, not a guessed test
 * of the defender state. Actual cast ledger and numeric dispatch are outside. */
bool marvel_defense_filter(const MarvelDefense *,bool damage_extended,int *,size_t,
                            MarvelShieldContactRead,void *,bool *dodged);
MarvelDefenseContactResult marvel_defense_contact(MarvelDefense *,MarvelDefenseFrame,
    MarvelStockShieldContact,float *defense_ttl,float swap_ttl,bool can_parry,bool can_block,
    bool success_block,bool automatic_block,bool breaker,bool nondefault_shield);

/* Hooks exactly before Character stamps result/queues pending. Parry starts
 * state36 before ProcessAttackResult sets instantaneous freeze. Dodge does NOT
 * use that normal victim pending/HP/outgoing-result branch. Do not dedupe it
 * using ordinary result ledger on these hooks. */
bool marvel_defense_on_parry(MarvelDefense *,MarvelSoloBody *,MarvelDefenseFrame,uintptr_t enemy_owner);
void marvel_defense_on_block(MarvelDefense *,uintptr_t actual_instigator);
void marvel_defense_on_dodge(MarvelDefense *,MarvelDefenseFrame,float swap_ttl,float *defense_ttl,
                             bool hero_passive_unlocked,bool owner_projectile,
                             bool converts_projectile);

#endif
