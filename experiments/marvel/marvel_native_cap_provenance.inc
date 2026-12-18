/* Optional source-only adapter; include after native combat.h. This is
 * callable only inside the current synchronous, verified raw-only cap route.
 * It neither attaches to Character/AttackResult nor installs a native hook. */
#include "marvel_effective_damage_provider.h"

typedef struct MarvelNativeCapProvenance {
    /* Borrowed resolved live type from the ORIGINAL HIT, observed at cap
     * entry. Caller guarantees it remains valid during virtual Hurt.
     * Never use AttackStats.damageType, native reaction enum, or type name. */
    const void *effective_type;
    const AttackStats *native_attack; /* consistency witness, may be NULL */
    const struct SceneObject *raw_owner; /* not credited owner, may be NULL */
    int32_t attack_id; /* clone consistency only, not a registry key */
    uint8_t native_type; /* clone consistency only, not a type identity */
    bool source_binding_verified;
} MarvelNativeCapProvenance;

/* Only the exact shallow clone with raw/nullable writes qualifies. A route
 * which changes effective type, owner or attack identity needs a different
 * live producer. Instance fields are sampled from the actual call argument
 * at evaluation, never frozen in the proof. Caller propagates this explicit
 * borrowed proof alongside the hit; it must not retain either or treat
 * checked equality alone as a proof that a hit is a clone.
 * Failure leaves out unchanged. */
static inline bool marvel_native_cap_effective_view(
    const DamageInfo *working_copy,const MarvelNativeCapProvenance *proof,
    MarvelEffectiveHitView *out)
{
    if(!working_copy || !working_copy->valid || !proof || !out ||
       !proof->source_binding_verified || !proof->effective_type ||
       working_copy->attack!=proof->native_attack ||
       working_copy->owner!=proof->raw_owner ||
       working_copy->attackId!=proof->attack_id ||
       working_copy->damageType!=proof->native_type)
        return false;
    *out=(MarvelEffectiveHitView){
        .damage=working_copy->damage,
        .player_override=working_copy->damagePlayer,
        .has_player_override=working_copy->hasDamagePlayer,
        .effective_type=proof->effective_type,
        .raw_owner=working_copy->owner
    };
    return true;
}
