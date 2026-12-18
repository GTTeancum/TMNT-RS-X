#ifndef MARVEL_PARTNER_POLICY_H
#define MARVEL_PARTNER_POLICY_H

#include <stdbool.h>
#include <stdint.h>

/* Opaque registry IDs; 0 is absent, never cast from or to a pointer. */
typedef uint64_t MarvelPartnerIdentity;

/* Marvel-only policy. Existing engine retains actual Player, movement,
 * character, animator, scene and damage objects. A seat identity is not an
 * actor identity: two distinct Player objects may be active for presentation,
 * but one owns the seat's CurrentHeroIndex. No copy/snapshot of HP/energy. */
typedef enum MarvelTeamHelp {
    MARVEL_TEAM_SWAP=0,MARVEL_TEAM_COMBO=1,MARVEL_TEAM_POWER=2,MARVEL_TEAM_SPECIAL=3,
    MARVEL_TEAM_DEFENSE=4,MARVEL_TEAM_LAUNCHER=5,MARVEL_TEAM_TEAM_SPECIAL=6,
    MARVEL_TEAM_DEAD_HERO=7,MARVEL_TEAM_NONE=8
} MarvelTeamHelp;
typedef enum MarvelPartnerActionField {
    MARVEL_ACTION_GROUND_SWAP,MARVEL_ACTION_AIR_SWAP,MARVEL_ACTION_COMBO_GROUND,
    MARVEL_ACTION_COMBO_AIR,MARVEL_ACTION_POWER,MARVEL_ACTION_DEFENSE,
    MARVEL_ACTION_LAUNCHER,MARVEL_ACTION_SPECIAL
} MarvelPartnerActionField;
typedef struct MarvelPartnerSeatView {
    MarvelPartnerIdentity seat;
    int hero_limit,hero_count,current_index,swap_cost;
    bool just_swapped,actor_in_cutscene;
} MarvelPartnerSeatView;
typedef struct MarvelPartnerSlotView {
    bool used,disabled;
    int hp;
} MarvelPartnerSlotView;
typedef struct MarvelPartnerActorView {
    MarvelPartnerIdentity scene,seat;
    int hero_index,state,hp,remote_role;
    bool active,visible;
    float z,floor_ignoring_pits;
} MarvelPartnerActorView;
typedef struct MarvelPartnerActionView {
    MarvelPartnerIdentity settings; /* actual CharacterInfo SwapActionSettings, optionally absent */
    int state;
} MarvelPartnerActionView;

typedef struct MarvelPartnerOps {
    void *ctx;
    bool (*read_seat)(void *,MarvelPartnerIdentity actor,MarvelPartnerSeatView *);
    bool (*read_roster_slot)(void *,MarvelPartnerIdentity seat,int index,MarvelPartnerSlotView *);
    bool (*scene_actor_for_hero)(void *,MarvelPartnerIdentity seat,int index,MarvelPartnerIdentity *);
    bool (*read_actor)(void *,MarvelPartnerIdentity actor,MarvelPartnerActorView *);
    bool (*read_team_swap_target)(void *,MarvelPartnerIdentity actor,MarvelPartnerIdentity *target);
    bool (*back_buffer)(void *,MarvelPartnerIdentity actor,unsigned index,bool consume,bool *active);
    bool (*swap_released)(void *,MarvelPartnerIdentity actor,bool *);
    bool (*clear_back_buffer)(void *,MarvelPartnerIdentity actor,unsigned index);
    bool (*try_consume_energy)(void *,MarvelPartnerIdentity actor,int cost,bool power,bool *consumed);
    bool (*set_current_index)(void *,MarvelPartnerIdentity seat,int index);
    bool (*set_just_swapped)(void *,MarvelPartnerIdentity seat,bool);
    bool (*play_outgoing_swap_sound)(void *,MarvelPartnerIdentity actor);
    bool (*play_common_swap_sound)(void *);
    bool (*play_partner_ko_sound)(void *,MarvelPartnerIdentity actor);
    bool (*activate)(void *,MarvelPartnerIdentity entrant,MarvelPartnerIdentity old_hero,MarvelPartnerIdentity target,MarvelTeamHelp);
    /* Live scene HUD: absent/non-MainHUD performs true no-op. #77 is a
     * targeted self-message with sendOverNetwork/reliable both true, letting
     * the existing message adapter gate actual transport. */
    bool (*notify_main_hud)(void *,MarvelPartnerIdentity scene,MarvelPartnerIdentity seat);
    bool (*send_owner_77)(void *,MarvelPartnerIdentity actor,int index);
    bool (*read_action)(void *,MarvelPartnerIdentity actor,MarvelPartnerActionField,MarvelPartnerActionView *);
    bool (*read_flight_floor_offset)(void *,float *);
} MarvelPartnerOps;

bool marvel_partner_is_active_hero(MarvelPartnerActorView,MarvelPartnerSeatView);
bool marvel_partner_is_active_player(MarvelPartnerActorView,MarvelPartnerSeatView);
bool marvel_partner_ready(const MarvelPartnerOps *,MarvelPartnerIdentity actor,int index,bool *ready);
bool marvel_partner_switch(const MarvelPartnerOps *,MarvelPartnerIdentity old_hero,int index,bool sound,MarvelTeamHelp);
bool marvel_partner_check_tap(const MarvelPartnerOps *,MarvelPartnerIdentity actor,bool *taken);
/* Existing BackBuffer updater owns the decrement and cutscene clear. This
 * extends only its Marvel-specific field after aging, using real pad levels. */
bool marvel_partner_refresh_buffer(float *post_age_slot5,bool press_edge,bool held,float input_buffer_duration);
/* Call from Player.PostTick after the existing Character.PostTick, before
 * other player PostTick actions, with scene freeze not actor hit stop. */
bool marvel_partner_clear_latch_at_post(const MarvelPartnerOps *,MarvelPartnerIdentity actor,float scene_freeze_duration);
/* Native GetSwapAction field-selection; DeadHero bypasses this function in
 * SelectActivatedState, and TeamSwap with null target intentionally yields
 * no record. Actual movement/sound/animation of the chosen action is native. */
bool marvel_partner_choose_entry_action(const MarvelPartnerOps *,MarvelPartnerIdentity actor,MarvelTeamHelp,
                                         MarvelPartnerIdentity validated_target,MarvelPartnerActionView *);

#endif
