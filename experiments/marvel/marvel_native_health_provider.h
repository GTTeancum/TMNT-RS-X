#ifndef MARVEL_NATIVE_HEALTH_PROVIDER_H
#define MARVEL_NATIVE_HEALTH_PROVIDER_H

#include "character.h"
#include "marvel_health_attachment.h"

typedef enum {
    MARVEL_HEALTH_REAL_DEFAULT,
    MARVEL_HEALTH_FIXED_HERO
} MarvelNativeHealthKind;

typedef struct {
    MarvelNativeHealthKind kind;
    union {
        Character *default_actor_cells;
        MarvelHeroSlotRef fixed_slot;
    } owner;
} MarvelNativeHealthView;

typedef struct {
    void *ctx;
    /* Checked native allocator record, not the current Scene.players view. */
    bool (*lookup_actor_attachment)(void *, MarvelHeroIdentity actor, uint64_t *allocation_lifetime,
                                    const MarvelHealthAttachment **);
    /* Actual still-installed, scoped HealthStat type and borrowed owner. */
    bool (*resolve_stat)(void *, MarvelHealthStatIdentity, MarvelNativeHealthView *);
    /* Adapter-local minimum. These never write HeroInfo or native Character.hp. */
    bool (*write_fixed_minimum)(void *, MarvelHealthStatIdentity, int32_t);
    bool (*read_fixed_minimum)(void *, MarvelHealthStatIdentity, int32_t *);
    /* Resolve the live participant.Heroes[fixed index] stable record, not
       roster-current/character catalog/actor identity. */
    bool (*resolve_fixed_hero_record)(void *, MarvelHeroSlotRef, MarvelHeroIdentity *);
    bool (*read_raw_hero_hp)(void *, MarvelHeroIdentity record, int32_t *);
    bool (*read_raw_hero_maximum)(void *, MarvelHeroIdentity record, int32_t *);
    bool (*write_raw_hero_hp)(void *, MarvelHeroIdentity record, int32_t);
    /* Root's source-backed actual CurrentStageData/IsPrologue provider. */
    bool (*read_current_stage)(void *, bool *exists, bool *is_prologue);
} MarvelNativeHealthProvider;

/* Signature matches MarvelPlayerHealthResetOps' callback slots. */
bool marvel_native_health_get_attached(void *provider, MarvelHeroIdentity actor, MarvelHealthStatIdentity *);
bool marvel_native_health_set_minimum(void *provider, MarvelHealthStatIdentity stat, int32_t minimum);

#endif
