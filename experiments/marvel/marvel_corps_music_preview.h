#ifndef MARVEL_CORPS_MUSIC_PREVIEW_H
#define MARVEL_CORPS_MUSIC_PREVIEW_H

#include "marvel_profile_hero_rows.h"

typedef struct {
    bool music_player_visible;
    bool selected_typed_music_file;
    /* Previously evaluated actual StartMusic button's authored MenuAction
     * on the focused GameMenu controller, never a hardcoded input button. */
    bool start_music_action_edge;
    uint64_t selected_music_id_object; /* Opaque identity, not a track hash/key. */
} MarvelCorpsMusicFrame;

typedef struct {
    void *menu;
    bool (*current_preview_object)(void *, uint64_t *);
    bool (*set_current_preview_object)(void *, uint64_t);
    bool (*set_pause_icon_visible)(void *, bool);
    bool (*set_play_icon_visible)(void *, bool);
    bool (*music_id_key)(void *, uint64_t actual_music_id_object, MarvelProfileHeroText *);
    bool (*vault_achievements_music_key)(void *, MarvelProfileHeroText *);
    bool (*current_music_key)(void *, MarvelProfileHeroText *);
    /* Use existing AudioManager/stream, copying or retaining the key as
     * needed. Exact overload has empty intro, loop and allow_resume true. */
    bool (*play_music)(void *, MarvelProfileHeroText key, MarvelProfileHeroText intro,
                       bool loop, bool allow_resume, float volume);
} MarvelCorpsMusicOps;

typedef enum {
    MARVEL_CORPS_MUSIC_NO_ACTION = 0,
    MARVEL_CORPS_MUSIC_ACTION_COMPLETE,
    MARVEL_CORPS_MUSIC_UNAVAILABLE,
    MARVEL_CORPS_MUSIC_INCOMPLETE
} MarvelCorpsMusicResult;

/* Shared application after actual page/selection/art work in CorpsFiles.Tick.
 * Does not poll input or update text scroll. ACTION_COMPLETE means owner
 * operations were accepted, not audible playback or playback persistence. */
MarvelCorpsMusicResult marvel_corps_music_tick_application(
    const MarvelCorpsMusicOps *, const MarvelCorpsMusicFrame *);
/* First operation of actual ClearInfo: stop only if a preview is owned. */
MarvelCorpsMusicResult marvel_corps_music_clear_info(const MarvelCorpsMusicOps *);

#endif
