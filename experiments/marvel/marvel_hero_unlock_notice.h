#ifndef MARVEL_HERO_UNLOCK_NOTICE_H
#define MARVEL_HERO_UNLOCK_NOTICE_H

#include "marvel_profile_hero_rows.h"

typedef struct {
    void *context;
    /* True with id 0: no local host or its Save isn't actual typed SaveGame. */
    bool (*get_local_host_save)(void *, uint64_t *id);
    bool (*hero_count)(void *, uint64_t, size_t *);
    bool (*get_hero_lock)(void *, uint64_t, size_t, uint8_t *);
    bool (*set_hero_lock)(void *, uint64_t, size_t, uint8_t);

    /* Actual UnlockHeroIcon direct children in order, under existing menu
     * owner. Non-AnimatedObjectControl children set animated_id=0. */
    bool (*icon_count)(void *, size_t *);
    bool (*icon_at)(void *, size_t, uint64_t *animated_id, MarvelProfileHeroText *name);
    bool (*catalog_name_at)(void *, size_t hero_index, MarvelProfileHeroText *);
    bool (*set_visible)(void *, uint64_t control, bool);
    bool (*get_visible)(void *, uint64_t control, bool *);
    bool (*play_animation)(void *, uint64_t control, const char *animation_name);
    bool (*set_shader_palette)(void *, uint64_t control, unsigned int);
    bool (*play_unlock_dialog)(void *, const char *exact_locid_prefix,
                              MarvelProfileHeroText child_name);
    /* Invoke actual shared state change, including its enter/leave actions.
     * Do not add a second state owner or short-circuit repeated requests. */
    bool (*change_to_hero_unlock_state)(void *);
} MarvelHeroUnlockNoticeOps;

typedef enum {
    MARVEL_NOTICE_NO_TYPED_LOCAL_PROFILE = 0,
    MARVEL_NOTICE_NO_POPUP,
    MARVEL_NOTICE_SHOWN,
    MARVEL_NOTICE_UNAVAILABLE,
    MARVEL_NOTICE_INCOMPLETE
} MarvelHeroUnlockNoticeResult;

/* Invoke at actual CharacterSelect setup or accepted state-3 continuation.
 * No save write, general input gate or fallback context. The caller owns
 * post-NO_POPUP behavior appropriate to its phase, and must never retry an
 * INCOMPLETE call as if no effects occurred. Claims require live typed
 * aligned catalog/group/provider with synchronous enumeration semantics. */
MarvelHeroUnlockNoticeResult marvel_setup_hero_unlock_notice(
    const MarvelHeroUnlockNoticeOps *ops);

#endif
