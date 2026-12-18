#ifndef MARVEL_SOLO_COMBAT_RING_H
#define MARVEL_SOLO_COMBAT_RING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { MARVEL_RING_SLOTS=10, MARVEL_RING_OPENING_BUGS=6 };

typedef struct MarvelRingPoint { float x,y,z; } MarvelRingPoint;
typedef struct MarvelRingRect { int x,y,w,h; } MarvelRingRect;
typedef struct MarvelRingTile { float height; unsigned flags; } MarvelRingTile;

/* requester==0 identifies direct owner point query; otherwise use requester's
 * actual Stage01 RigidBody FindFloorHeight3D with collision rect inflated -1.
 * False means unavailable evidence, not a pit or an invented plane. */
typedef bool (*MarvelRingFloor)(void *,unsigned requester,MarvelRingPoint,MarvelRingTile *);

typedef bool (*MarvelRingReadHeight)(void *,float x,float y,MarvelRingTile *);
typedef struct MarvelRingStageHeight {
    MarvelRingReadHeight read_height;
    void *context;
    MarvelRingRect actual_bug_collision_box;
} MarvelRingStageHeight;

/* Adapter for Playfield.GetHeightAtPos sampled exactly in source order.
 * Only the measured opener body wider/taller than one (8-unit) cell is allowed.
 * Return original packed flags with height; do not map a wall/unknown to floor. */
bool marvel_ring_opening_height(void *,unsigned requester,MarvelRingPoint,MarvelRingTile *);


typedef struct MarvelRingConfig {
    float close_offset,medium_offset,far_offset,wait_x,wait_y,reachable_height;
    float base_token_cooldown,high_hp_extra,low_hp_extra,max_hp_extra,med_hp_extra;
    int starting_max_hp,max_attack_occupants,tokens;
} MarvelRingConfig;

typedef struct MarvelRingSlotState {
    unsigned occupant; /* 0 empty, authored Bug IDs normalized to 1..6. */
    unsigned action;   /* Stock action1 or action2, tracked independently. */
} MarvelRingSlotState;

typedef struct MarvelRingFoeRef {
    int slot; /* -1 none; can be stale when stock steal overwrites occupant. */
    float poll_remaining;
    bool deferred_release;
} MarvelRingFoeRef;

typedef struct MarvelSoloCombatRing {
    MarvelRingConfig cfg;
    MarvelRingRect bounds;
    MarvelRingSlotState slots[MARVEL_RING_SLOTS];
    MarvelRingFoeRef foe[MARVEL_RING_OPENING_BUGS];
    unsigned token_holders;
    float *cooldowns; /* Caller-owned; preserve through scene/actor updates. */
    size_t cooldown_count,cooldown_capacity;
} MarvelSoloCombatRing;

typedef struct MarvelRingSample {
    MarvelRingPoint owner_position,owner_ground;
    MarvelRingPoint foe[MARVEL_RING_OPENING_BUGS];
    unsigned known_foes_mask;
    float owner_vulnerability_reach_x,min_reach_x,max_reach_x;
    bool scene_available,scene_allows_pits;
    MarvelRingFloor floor;
    void *floor_context;
} MarvelRingSample;

typedef enum MarvelRingResult {
    MARVEL_RING_UNSUPPORTED, MARVEL_RING_NO_SLOT,
    MARVEL_RING_UNCHANGED_NO_POLL, MARVEL_RING_ASSIGNED
} MarvelRingResult;

bool marvel_ring_init(MarvelSoloCombatRing *,const MarvelRingConfig *,float *cooldowns,size_t capacity);
int marvel_ring_attack_slot(unsigned physical_layer,bool right);
bool marvel_ring_destination(const MarvelSoloCombatRing *,const MarvelRingSample *,
                             unsigned requester,unsigned slot,MarvelRingPoint *out);
bool marvel_ring_has_token(const MarvelSoloCombatRing *,unsigned actor);
bool marvel_ring_request_token(MarvelSoloCombatRing *,unsigned actor,bool player_attackable,
                               bool ignore_cooldown);
bool marvel_ring_release_token(MarvelSoloCombatRing *,unsigned actor,bool cooldown,
                                int current_hp,float hp_ratio);
/* Player's CombatRing.Tick, late in authored object order: update actual
 * full-screen bounds (not trimmed actor camera collision region), decay token time. */
bool marvel_ring_owner_tick(MarvelSoloCombatRing *,float dt,bool camera_available,MarvelRingRect screen);
bool marvel_ring_attack_slot_available(const MarvelSoloCombatRing *);
bool marvel_ring_is_full(const MarvelSoloCombatRing *);

/* Physical single-ring selector; requested types and layer mask are distinct.
 * No layer weighting here. forced_side is -1,0,+1; Wait ignores that filter.
 * Stock local authored Bug path claims the slot; without-claim networking/grab
 * is deliberately excluded. This records retail's stale prior claim on a steal. */
MarvelRingResult marvel_ring_select(MarvelSoloCombatRing *,const MarvelRingSample *,
                                   unsigned requester,unsigned requested_types,
                                   unsigned layer_mask,int forced_side);

/* Enemy.CheckCombatRingSlot at its actual Idle/Seek/Roam call site. Unguarded
 * stock returns true ("unchanged") when it didn't poll; -1/unsupported is not
 * a real selection. No fallback slot types for these ordinary enemies. */
MarvelRingResult marvel_ring_poll(MarvelSoloCombatRing *,const MarvelRingSample *,
                                 unsigned requester,float dt,bool authority,bool can_acquire,
                                 bool has_target,unsigned layer_mask,int forced_side,
                                 int player_hp,float player_hp_ratio);

/* Same ring, stock authority. StopAttack(false) uses token-only release even
 * when not held; FinishAttack uses both; knockdown/KO marks and releases in the
 * next Enemy.Tick prelude. Wave lease/HP and motion are entirely separate. */
bool marvel_ring_release_slot(MarvelSoloCombatRing *,unsigned requester);
bool marvel_ring_release_if_held_and_slot(MarvelSoloCombatRing *,unsigned requester,
                                         int hp,float hp_ratio);
void marvel_ring_mark_deferred_release(MarvelSoloCombatRing *,unsigned requester);
bool marvel_ring_foe_tick_prelude(MarvelSoloCombatRing *,unsigned requester,int hp,float hp_ratio);
bool marvel_ring_set_slot_action(MarvelSoloCombatRing *,unsigned requester,unsigned action);

#endif
