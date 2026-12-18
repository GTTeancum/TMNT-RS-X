#ifndef MARVEL_NO_KO_CAP_H
#define MARVEL_NO_KO_CAP_H

#include "marvel_attack_effect_facts.h"

typedef enum MarvelNoKOCapRoute {
    MARVEL_NO_KO_CAP_NOT_SELECTED,
    MARVEL_NO_KO_CAP_VERIFIED_CHARACTER_INTERNAL_HURT,
    MARVEL_NO_KO_CAP_UNBOUND_ROUTE
} MarvelNoKOCapRoute;

typedef enum MarvelNoKOCurrentAttack {
    MARVEL_NO_KO_ATTACK_UNOBSERVED,
    MARVEL_NO_KO_ATTACK_ABSENT,
    MARVEL_NO_KO_ATTACK_TYPED
} MarvelNoKOCurrentAttack;

/* No defaults: these facts must come from the actual InternalHurt owner.
 * read_current_hp is the virtual getter, not the earlier result HP snapshot.
 * The caller already evaluated the original hit against this victim through
 * its actual effective-damage path. The computed value is never written back. */
typedef struct MarvelNoKOCapView {
    bool is_source_player, is_source_attack_recovery, actor_no_ko_armor;
    MarvelNoKOCurrentAttack current_attack;
    const MarvelAttackEffectFacts *current_effect;
    float original_effective_damage;
    void *victim;
    int32_t (*read_current_hp)(void *victim);
} MarvelNoKOCapView;

typedef struct MarvelNoKOCapWrite {
    /* True: set the nullable Player override to a present value, even zero.
     * False: set only the non-Player raw field, retaining any Player override. */
    bool set_player_override;
    float raw_value;
} MarvelNoKOCapWrite;

typedef enum MarvelNoKOCapResult {
    MARVEL_NO_KO_CAP_IGNORED,
    MARVEL_NO_KO_CAP_UNSUPPORTED,
    MARVEL_NO_KO_CAP_UNAVAILABLE,
    MARVEL_NO_KO_CAP_NOT_APPLIED,
    MARVEL_NO_KO_CAP_APPLIED
} MarvelNoKOCapResult;

/* The APPLIED path only selects the cap. Caller shallow-clones the real
 * typed hit first, reads virtual CurrentHP again, and uses the write helper
 * below. NOT_APPLIED leaves the distinct stock forced-KO branch eligible. */
static inline MarvelNoKOCapResult marvel_no_ko_cap_decide(
    MarvelNoKOCapRoute route,const MarvelNoKOCapView *v)
{
    if(route==MARVEL_NO_KO_CAP_NOT_SELECTED) return MARVEL_NO_KO_CAP_IGNORED;
    if(route!=MARVEL_NO_KO_CAP_VERIFIED_CHARACTER_INTERNAL_HURT)
        return MARVEL_NO_KO_CAP_UNSUPPORTED;
    if(!v) return MARVEL_NO_KO_CAP_UNAVAILABLE;
    bool protects=v->actor_no_ko_armor;
    if(!protects) {
        if(v->current_attack==MARVEL_NO_KO_ATTACK_TYPED && v->current_effect)
            protects=v->current_effect->gives_attack_no_ko_cap;
        else if(v->current_attack!=MARVEL_NO_KO_ATTACK_ABSENT)
            return MARVEL_NO_KO_CAP_UNAVAILABLE;
    }
    if(!protects || (v->is_source_player && v->is_source_attack_recovery))
        return MARVEL_NO_KO_CAP_NOT_APPLIED;
    if(!v->victim || !v->read_current_hp) return MARVEL_NO_KO_CAP_UNAVAILABLE;
    /* IL branches out for larger *or unordered* float comparison. */
    if(!((float)v->read_current_hp(v->victim)<=v->original_effective_damage))
        return MARVEL_NO_KO_CAP_NOT_APPLIED;
    return MARVEL_NO_KO_CAP_APPLIED;
}

/* Use only after successful selection and actual local clone. Source uses
 * a fresh virtual HP result here, not the threshold/result HP snapshots. */
static inline MarvelNoKOCapWrite marvel_no_ko_cap_after_clone(
    bool is_source_player,int32_t hp)
{
    const int32_t minus_one=hp==INT32_MIN ? INT32_MAX : hp-1;
    return (MarvelNoKOCapWrite){is_source_player,(float)minus_one};
}

#endif
