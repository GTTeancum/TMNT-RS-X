#include "marvel_native_health_provider.h"

bool marvel_native_health_get_attached(void *provider, MarvelHeroIdentity actor, MarvelHealthStatIdentity *out)
{
    const MarvelNativeHealthProvider *ops = provider;
    const MarvelHealthAttachment *installed = NULL;
    uint64_t lifetime = 0;
    return ops && actor && out && ops->lookup_actor_attachment &&
           ops->lookup_actor_attachment(ops->ctx, actor, &lifetime, &installed) &&
           marvel_health_read_attachment(installed, lifetime, out);
}

bool marvel_native_health_set_minimum(void *provider, MarvelHealthStatIdentity stat, int32_t minimum)
{
    const MarvelNativeHealthProvider *ops = provider;
    MarvelNativeHealthView view;
    if (!ops || !stat || !ops->resolve_stat || !ops->resolve_stat(ops->ctx, stat, &view))
        return false;

    const int32_t raw_min = minimum < 0 ? 0 : minimum;
    if (view.kind == MARVEL_HEALTH_REAL_DEFAULT) {
        Character *c = view.owner.default_actor_cells;
        if (!c || c->obj.kind != OBJ_PLAYER)
            return false;
        c->minHP = raw_min;
        c->hp = marvel_health_slot_clamp(c->hp, c->minHP, c->maxHP);
        return true;
    }
    if (view.kind != MARVEL_HEALTH_FIXED_HERO || !view.owner.fixed_slot.seat ||
        !ops->write_fixed_minimum || !ops->read_fixed_minimum || !ops->resolve_fixed_hero_record ||
        !ops->read_raw_hero_hp || !ops->read_raw_hero_maximum || !ops->write_raw_hero_hp ||
        !ops->read_current_stage)
        return false;

    void *context = ops->ctx;
    MarvelHeroIdentity record = 0;
    int32_t unchanged_hp;
    if (!ops->write_fixed_minimum(context, stat, raw_min) ||
        !ops->resolve_fixed_hero_record(context, view.owner.fixed_slot, &record) ||
        !record || !ops->read_raw_hero_hp(context, record, &unchanged_hp))
        return false;

    /* MinHP.set invokes virtual HP.set after fetching HP. That setter
       starts by resolving the same fixed HeroInfo afresh. */
    bool has_stage = false, prologue = false;
    int32_t applied_min = 0, max_hp;
    record = 0;
    if (!ops->resolve_fixed_hero_record(context, view.owner.fixed_slot, &record) || !record ||
        !ops->read_current_stage(context, &has_stage, &prologue) ||
        (!(has_stage && prologue) && !ops->read_fixed_minimum(context, stat, &applied_min)) ||
        !ops->read_raw_hero_maximum(context, record, &max_hp))
        return false;
    const int32_t floor = marvel_fixed_hero_hp_floor(applied_min, has_stage, prologue);
    const int32_t capped = marvel_health_slot_clamp(unchanged_hp, floor, max_hp);
    return ops->write_raw_hero_hp(context, record, capped);
}
