#ifndef MARVEL_FIXED_HERO_SLOT_H
#define MARVEL_FIXED_HERO_SLOT_H

#include <stdbool.h>
#include <stdint.h>

typedef uint64_t MarvelHeroIdentity; /* 0 absent; opaque identity, not a pointer cast */
typedef struct MarvelHeroSlotRef {
    MarvelHeroIdentity seat;
    uint32_t index;
} MarvelHeroSlotRef;
typedef struct MarvelFixedHeroBinding {
    MarvelHeroIdentity actor;
    MarvelHeroSlotRef own,alternate;
} MarvelFixedHeroBinding;

typedef struct MarvelSharedNativeHP {
    int32_t hp,max_hp,min_hp;
} MarvelSharedNativeHP;
/* Persistent per-hero runtime extras, read from the sole owning slot. No HP
 * copy, player state, save record, or duplicate damage arithmetic here. */
typedef struct MarvelHeroRuntimeResources {
    int32_t hp_to_recover,energy,max_energy,ammo,max_ammo;
    float energy_cost_scale,energy_regen_timer,ammo_refill_cooldown;
} MarvelHeroRuntimeResources;

typedef struct MarvelFixedHeroOps {
    void *ctx;
    /* Actor index (never the current seat hero index) and roster limit/count. */
    bool (*read_actor_slot)(void *,MarvelHeroIdentity actor,MarvelHeroIdentity *,uint32_t *player_index,
                            uint32_t *hero_limit,uint32_t *hero_count);
    /* Adapter maps exactly this fixed slot to native health cells. A persistent
     * native actor may own them; if its native lifetime changes, use the
     * engine's native session carry to rebind that same hero, not save data. */
    bool (*read_shared_native_hp)(void *,MarvelHeroSlotRef,MarvelSharedNativeHP *);
    /* SetPlayerInfo attach: use existing Player/Character lifecycle and HP
     * clamp, wrapping references not copying from another currently-active hero. */
    bool (*attach_native_health_owner)(void *,const MarvelFixedHeroBinding *);
    bool (*read_resources)(void *,MarvelHeroSlotRef,MarvelHeroRuntimeResources *);
    /* Sole resource owner does the normal [0, MaxHP] clamp on this field;
     * unlike HP changes it does not use minHP/prologue-effective floor. */
    bool (*set_recover_target_raw)(void *,MarvelHeroSlotRef,int32_t requested);
    bool (*reset_actor_recovery_delay)(void *,MarvelHeroIdentity actor);
} MarvelFixedHeroOps;

bool marvel_fixed_hero_bind(const MarvelFixedHeroOps *,MarvelHeroIdentity,MarvelFixedHeroBinding *);
bool marvel_fixed_hero_read_hp(const MarvelFixedHeroOps *,const MarvelFixedHeroBinding *,MarvelSharedNativeHP *);
bool marvel_fixed_hero_read_resources(const MarvelFixedHeroOps *,const MarvelFixedHeroBinding *,
                                      bool alternate,MarvelHeroRuntimeResources *);
bool marvel_fixed_hero_recover_target(const MarvelFixedHeroOps *,const MarvelFixedHeroBinding *,int32_t *);
bool marvel_fixed_hero_set_recover_target(const MarvelFixedHeroOps *,const MarvelFixedHeroBinding *,int32_t);

/* Only the PlayerHealthStat HP setter's effective floor uses the original
 * prologue override. Keep minHP schema/actual HP arithmetic in native code. */
int32_t marvel_fixed_hero_hp_floor(int32_t native_min,bool stage_exists,bool is_prologue);

/* Runtime setup from authored settings + saved progression-derived reward
 * counts. Caller is the actual GamePlayerHeroInfo.StartGame visit, and gets
 * reward IDs ExtraHP(1), FocusUpgrade(2) by saved CHARACTER catalog index. */
typedef struct MarvelHeroStartGameFields {
    int32_t max_hp,max_energy;
    float energy_cost_scale;
} MarvelHeroStartGameFields;
bool marvel_fixed_hero_start_game_fields(int32_t starting_max_hp,int32_t energy_per_bar,
    int32_t rank_extra_hp,int32_t rank_focus_upgrades,MarvelHeroStartGameFields *);

/* This source rule proposes only values on the real local StartLevel visit;
 * existing native setters perform HP, recover, energy (including message
 * 39), regen and ammo steps in that order. No actor-level healing on swap. */
typedef struct MarvelHeroStartLevelFields {
    bool apply,write_hp;
    int32_t hp,recover_target,energy,ammo;
    float energy_regen_timer;
} MarvelHeroStartLevelFields;
bool marvel_fixed_hero_start_level_fields(bool local_owner,bool arcade,MarvelSharedNativeHP,
    MarvelHeroRuntimeResources,MarvelHeroStartLevelFields *);

#endif
