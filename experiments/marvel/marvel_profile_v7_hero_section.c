#include "marvel_profile_v7_hero_section.h"

static bool read_text(const MarvelProfileV7Reader *r, MarvelProfileHeroText *out)
{
    return r->text(r->context, out) && (out->bytes || !out->length);
}

MarvelProfileSectionResult marvel_profile_v7_read_hero_section(
    const MarvelProfileV7Reader *r, const MarvelProfileV7ReadContext *p,
    MarvelProfileDecodedHeroRow *rows, size_t capacity,
    MarvelProfileV7HeroSection *section)
{
    if (!r || !r->i32 || !r->u8 || !r->text || !p || !section ||
        (capacity && !rows))
        return MARVEL_PROFILE_SECTION_BAD_INPUT;

    MarvelProfileV7HeroSection out = {0};
    int32_t value;
    uint8_t byte;
    void *const ctx = r->context;
    if (!r->i32(ctx, &value))
        return MARVEL_PROFILE_SECTION_BAD_READ;
    if (value != 7)
        return MARVEL_PROFILE_SECTION_UNSUPPORTED_VERSION;
    if (!r->i32(ctx, &value))
        return MARVEL_PROFILE_SECTION_BAD_READ;
    if (value != 1)
        return MARVEL_PROFILE_SECTION_UNSUPPORTED_VERSION;

    if (p->stats_and_achievements_enabled) {
        int32_t count;
        MarvelProfileHeroText ignored;
        if (!r->i32(ctx, &count))
            return MARVEL_PROFILE_SECTION_BAD_READ;
        for (int32_t i = 0; i < count; ++i)
            if (!read_text(r, &ignored) || !r->u8(ctx, &byte))
                return MARVEL_PROFILE_SECTION_BAD_READ;
        if (!r->i32(ctx, &count))
            return MARVEL_PROFILE_SECTION_BAD_READ;
        for (int32_t i = 0; i < count; ++i) {
            if (!read_text(r, &ignored) || !r->u8(ctx, &byte))
                return MARVEL_PROFILE_SECTION_BAD_READ;
            /* Each int or float value and its increment is four bytes. */
            if ((byte == 0 || byte == 1) &&
                (!r->i32(ctx, &value) || !r->i32(ctx, &value)))
                return MARVEL_PROFILE_SECTION_BAD_READ;
        }
    }

    uint8_t saved_player;
    if (!read_text(r, &out.last_stage_played) ||
        !r->u8(ctx, &saved_player) || !r->u8(ctx, &out.serialized_save_slot) ||
        !r->u8(ctx, &byte))
        return MARVEL_PROFILE_SECTION_BAD_READ;
    out.accepted_eula = byte != 0;
    if (saved_player != p->actual_player_index)
        return MARVEL_PROFILE_SECTION_WRONG_PLAYER;
    if (p->leaderboard_singleton_present && !read_text(r, &out.leaderboard_username))
        return MARVEL_PROFILE_SECTION_BAD_READ;
    if (!read_text(r, &out.player_name) || !r->u8(ctx, &byte) || !r->i32(ctx, &value))
        return MARVEL_PROFILE_SECTION_BAD_READ;
    out.vibration = byte != 0;

    /* Stock counted loops only visit entries while signed i < count. */
    if (value > 0) {
        if ((uint64_t)value > (uint64_t)capacity)
            return MARVEL_PROFILE_SECTION_NO_SPACE;
        out.hero_row_count = (size_t)value;
    }
    for (size_t i = 0; i < out.hero_row_count; ++i) {
        MarvelProfileDecodedHeroRow row;
        if (!read_text(r, &row.saved_internal_name) || !r->u8(ctx, &byte) ||
            !r->i32(ctx, &row.progress.total_xp) || !r->u8(ctx, &row.progress.lock_state))
            return MARVEL_PROFILE_SECTION_BAD_READ;
        row.progress.game_complete = byte != 0;
        rows[i] = row;
    }
    *section = out;
    return MARVEL_PROFILE_SECTION_OK;
}
