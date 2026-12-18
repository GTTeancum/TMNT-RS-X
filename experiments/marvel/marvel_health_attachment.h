#ifndef MARVEL_HEALTH_ATTACHMENT_H
#define MARVEL_HEALTH_ATTACHMENT_H

#include "marvel_player_health_reset.h"

/* This single installed reference lives with actual native player storage,
   not with Scene.players, a borrowed scene ID, or the current participant row. */
typedef struct {
    uint64_t allocation_lifetime;
    MarvelHealthStatIdentity installed;
} MarvelHealthAttachment;

typedef struct {
    void *ctx;
    /* Real new PlayerHealthStat equivalent for this fixed slot. Constructor
       reads and reclamps slot HP using the actual provider before returning. */
    bool (*construct_fixed_and_reclamp_hp)(void *, MarvelHeroSlotRef, MarvelHealthStatIdentity *);
} MarvelHealthAttachOps;

/* For the genuine new DamageTaker lifetime, using the allocator's already
   created default HealthStat. Zero-initialize the sidecar once. */
bool marvel_health_install_default(MarvelHealthAttachment *, uint64_t allocation_lifetime,
                                   MarvelHealthStatIdentity real_default);

bool marvel_health_read_attachment(const MarvelHealthAttachment *, uint64_t allocation_lifetime,
                                   MarvelHealthStatIdentity *);

/* Used from MarvelFixedHeroOps.attach_native_health_owner. A real actor's
   borrowed identity is validated separately against this allocator record.
   displaced is the old installed reference for the provider's lifetime owner. */
bool marvel_health_replace_with_fixed(MarvelHealthAttachment *, uint64_t allocation_lifetime,
                                      MarvelHeroIdentity checked_actor, const MarvelFixedHeroBinding *,
                                      const MarvelHealthAttachOps *, MarvelHealthStatIdentity *displaced);

/* Call only after genuine Character.Uninit completes. Not at Reset, LoseFocus,
   Active=false, pooled Unspawn, or removal from scene participant records. */
bool marvel_health_clear_after_character_uninit(MarvelHealthAttachment *, uint64_t allocation_lifetime,
                                                MarvelHealthStatIdentity *displaced);

#endif
