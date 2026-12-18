#include "marvel_corps_music_preview.h"

#include <string.h>

static bool valid(MarvelProfileHeroText t)
{
    return t.bytes || !t.length;
}

static bool equal(MarvelProfileHeroText a, MarvelProfileHeroText b)
{
    return a.length == b.length &&
           (!a.length || memcmp(a.bytes, b.bytes, a.length) == 0);
}

static bool playback(const MarvelCorpsMusicOps *o, MarvelProfileHeroText key)
{
    const MarvelProfileHeroText empty = {0};
    return o->play_music(o->menu, key, empty, true, true, 1.0f);
}

static bool can_stop(const MarvelCorpsMusicOps *o)
{
    return o->set_current_preview_object && o->set_pause_icon_visible &&
           o->set_play_icon_visible && o->vault_achievements_music_key &&
           o->play_music;
}

static bool stop(const MarvelCorpsMusicOps *o)
{
    MarvelProfileHeroText background;
    return o->set_current_preview_object(o->menu, 0) &&
           o->set_pause_icon_visible(o->menu, false) &&
           o->set_play_icon_visible(o->menu, true) &&
           o->vault_achievements_music_key(o->menu, &background) &&
           valid(background) && playback(o, background);
}

MarvelCorpsMusicResult marvel_corps_music_clear_info(const MarvelCorpsMusicOps *o)
{
    uint64_t current;
    if (!o || !o->current_preview_object || !o->current_preview_object(o->menu, &current))
        return MARVEL_CORPS_MUSIC_UNAVAILABLE;
    if (!current)
        return MARVEL_CORPS_MUSIC_NO_ACTION;
    if (!can_stop(o))
        return MARVEL_CORPS_MUSIC_UNAVAILABLE;
    return stop(o) ? MARVEL_CORPS_MUSIC_ACTION_COMPLETE : MARVEL_CORPS_MUSIC_INCOMPLETE;
}

MarvelCorpsMusicResult marvel_corps_music_tick_application(
    const MarvelCorpsMusicOps *o, const MarvelCorpsMusicFrame *f)
{
    if (!o || !f || !o->current_preview_object)
        return MARVEL_CORPS_MUSIC_UNAVAILABLE;
    bool changed = false;
    if (f->music_player_visible && f->selected_typed_music_file && f->start_music_action_edge) {
        uint64_t current;
        const uint64_t selected = f->selected_music_id_object;
        if (!selected || !o->current_preview_object(o->menu, &current))
            return MARVEL_CORPS_MUSIC_UNAVAILABLE;

        if (selected == current) {
            if (!can_stop(o))
                return MARVEL_CORPS_MUSIC_UNAVAILABLE;
            if (!stop(o))
                return MARVEL_CORPS_MUSIC_INCOMPLETE;
        } else {
            if (!o->set_current_preview_object || !o->set_pause_icon_visible ||
                !o->set_play_icon_visible || !o->music_id_key || !o->play_music)
                return MARVEL_CORPS_MUSIC_UNAVAILABLE;
            MarvelProfileHeroText key;
            if (!o->set_current_preview_object(o->menu, selected) ||
                !o->set_pause_icon_visible(o->menu, true) ||
                !o->set_play_icon_visible(o->menu, false) ||
                !o->music_id_key(o->menu, selected, &key) || !valid(key) ||
                !playback(o, key))
                return MARVEL_CORPS_MUSIC_INCOMPLETE;
        }
        changed = true;
    }

    uint64_t current;
    if (!o->current_preview_object(o->menu, &current))
        return changed ? MARVEL_CORPS_MUSIC_INCOMPLETE : MARVEL_CORPS_MUSIC_UNAVAILABLE;
    if (!current) {
        MarvelProfileHeroText playing, background;
        if (!o->current_music_key || !o->vault_achievements_music_key ||
            !o->current_music_key(o->menu, &playing) || !valid(playing) ||
            !o->vault_achievements_music_key(o->menu, &background) || !valid(background))
            return changed ? MARVEL_CORPS_MUSIC_INCOMPLETE : MARVEL_CORPS_MUSIC_UNAVAILABLE;
        if (!equal(playing, background)) {
            if (!o->play_music)
                return changed ? MARVEL_CORPS_MUSIC_INCOMPLETE : MARVEL_CORPS_MUSIC_UNAVAILABLE;
            if (!playback(o, background))
                return MARVEL_CORPS_MUSIC_INCOMPLETE;
            changed = true;
        }
    }
    return changed ? MARVEL_CORPS_MUSIC_ACTION_COMPLETE : MARVEL_CORPS_MUSIC_NO_ACTION;
}
