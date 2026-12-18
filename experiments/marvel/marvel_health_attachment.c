#include "marvel_health_attachment.h"

bool marvel_health_install_default(MarvelHealthAttachment *attachment, uint64_t allocation_lifetime,
                                   MarvelHealthStatIdentity real_default)
{
    if (!attachment || !allocation_lifetime || !real_default || attachment->allocation_lifetime ||
        attachment->installed)
        return false;
    *attachment = (MarvelHealthAttachment){allocation_lifetime, real_default};
    return true;
}

bool marvel_health_read_attachment(const MarvelHealthAttachment *attachment, uint64_t allocation_lifetime,
                                   MarvelHealthStatIdentity *out)
{
    if (!attachment || !allocation_lifetime || !out ||
        attachment->allocation_lifetime != allocation_lifetime || !attachment->installed)
        return false;
    *out = attachment->installed;
    return true;
}

bool marvel_health_replace_with_fixed(MarvelHealthAttachment *attachment, uint64_t allocation_lifetime,
                                      MarvelHeroIdentity checked_actor, const MarvelFixedHeroBinding *binding,
                                      const MarvelHealthAttachOps *ops, MarvelHealthStatIdentity *displaced)
{
    MarvelHealthStatIdentity old;
    if (!checked_actor || !binding || binding->actor != checked_actor || !binding->own.seat ||
        !ops || !ops->construct_fixed_and_reclamp_hp || !displaced ||
        !marvel_health_read_attachment(attachment, allocation_lifetime, &old))
        return false;
    MarvelHealthStatIdentity next = 0;
    if (!ops->construct_fixed_and_reclamp_hp(ops->ctx, binding->own, &next) || !next || next == old ||
        attachment->allocation_lifetime != allocation_lifetime || attachment->installed != old)
        return false;
    attachment->installed = next;
    *displaced = old;
    return true;
}

bool marvel_health_clear_after_character_uninit(MarvelHealthAttachment *attachment, uint64_t allocation_lifetime,
                                                MarvelHealthStatIdentity *displaced)
{
    if (!marvel_health_read_attachment(attachment, allocation_lifetime, displaced))
        return false;
    *attachment = (MarvelHealthAttachment){0};
    return true;
}
