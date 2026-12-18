#include "marvel_hero_unlock_notice.h"

#include <string.h>

static bool valid(MarvelProfileHeroText t)
{
    return t.bytes || !t.length;
}

static bool same(MarvelProfileHeroText a, MarvelProfileHeroText b)
{
    return a.length == b.length &&
           (!a.length || memcmp(a.bytes, b.bytes, a.length) == 0);
}

MarvelHeroUnlockNoticeResult marvel_setup_hero_unlock_notice(
    const MarvelHeroUnlockNoticeOps *ops)
{
    if (!ops || !ops->get_local_host_save)
        return MARVEL_NOTICE_UNAVAILABLE;
    void *const ctx = ops->context;
    uint64_t save;
    if (!ops->get_local_host_save(ctx, &save))
        return MARVEL_NOTICE_UNAVAILABLE;
    if (!save)
        return MARVEL_NOTICE_NO_TYPED_LOCAL_PROFILE;

    size_t heroes;
    if (!ops->hero_count || !ops->get_hero_lock ||
        !ops->hero_count(ctx, save, &heroes))
        return MARVEL_NOTICE_UNAVAILABLE;
    bool attempted_mutation = false;
    for (size_t i = 0; i < heroes; ++i) {
        uint8_t lock;
        if (!ops->get_hero_lock(ctx, save, i, &lock))
            return attempted_mutation ? MARVEL_NOTICE_INCOMPLETE : MARVEL_NOTICE_UNAVAILABLE;
        if (lock != 2)
            continue;
        if (!ops->set_hero_lock || !ops->icon_count || !ops->icon_at ||
            !ops->catalog_name_at || !ops->set_visible || !ops->get_visible ||
            !ops->play_animation || !ops->set_shader_palette || !ops->play_unlock_dialog ||
            !ops->change_to_hero_unlock_state)
            return attempted_mutation ? MARVEL_NOTICE_INCOMPLETE : MARVEL_NOTICE_UNAVAILABLE;

        /* Source consumes first, even if no control can show this hero. */
        attempted_mutation = true;
        size_t children;
        if (!ops->set_hero_lock(ctx, save, i, 1) || !ops->icon_count(ctx, &children))
            return MARVEL_NOTICE_INCOMPLETE;

        bool showed = false;
        for (size_t j = 0; j < children; ++j) {
            uint64_t icon;
            MarvelProfileHeroText name;
            if (!ops->icon_at(ctx, j, &icon, &name))
                return MARVEL_NOTICE_INCOMPLETE;
            if (!icon)
                continue;
            MarvelProfileHeroText hero_name;
            bool visible;
            if (!valid(name) || !ops->catalog_name_at(ctx, i, &hero_name) || !valid(hero_name) ||
                !ops->set_visible(ctx, icon, same(name, hero_name)) ||
                !ops->get_visible(ctx, icon, &visible))
                return MARVEL_NOTICE_INCOMPLETE;
            if (!visible)
                continue;
            if (!ops->play_animation(ctx, icon, "Selectscreen") ||
                !ops->set_shader_palette(ctx, icon, 1) ||
                !ops->play_unlock_dialog(ctx, "mnuHeroUnlocked", name) ||
                !ops->change_to_hero_unlock_state(ctx))
                return MARVEL_NOTICE_INCOMPLETE;
            showed = true;
        }
        if (showed)
            return MARVEL_NOTICE_SHOWN;
    }
    return MARVEL_NOTICE_NO_POPUP;
}
