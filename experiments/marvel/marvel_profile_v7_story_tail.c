#include "marvel_profile_v7_story_tail.h"

static bool read_text(const MarvelProfileV7Reader *r, MarvelProfileHeroText *out)
{
    return r->text(r->context, out) && (out->bytes || !out->length);
}

MarvelProfileV7StoryTailResult marvel_profile_v7_read_story_tail(
    const MarvelProfileV7StoryReader *r,
    bool (*stage_row)(void *, const MarvelProfileV7TailRow *),
    bool (*check_story_key)(void *, MarvelProfileHeroText, bool *duplicate),
    void *staging, MarvelProfileV7StoryTail *tail)
{
    if (!r || !r->base || !r->base->i32 || !r->base->u8 || !r->base->text ||
        !r->i64 || !r->single_bits || !r->read_guid_bytes || !r->parse_guid_text ||
        !r->parse_custom_setting || !r->at_exact_end || !stage_row ||
        !check_story_key || !tail)
        return MARVEL_PROFILE_TAIL_BAD_INPUT;

    const MarvelProfileV7Reader *const b = r->base;
    void *const ctx = b->context;
    int32_t count;
    if (!b->i32(ctx, &count))
        return MARVEL_PROFILE_TAIL_BAD_READ;
    for (int32_t i = 0; i < count; ++i) {
        MarvelProfileV7TailRow row = {0};
        int32_t challenge_count;
        row.kind = MARVEL_PROFILE_TAIL_STAGE;
        row.index = (size_t)i;
        if (!read_text(b, &row.text) ||
            !b->i32(ctx, &row.value.stage.completions) ||
            !b->i32(ctx, &row.value.stage.best_score) ||
            !r->single_bits(ctx, &row.value.stage.binary32_time_bits) ||
            !b->i32(ctx, &challenge_count))
            return MARVEL_PROFILE_TAIL_BAD_READ;
        row.value.stage.challenge_count = challenge_count > 0 ? (size_t)challenge_count : 0;
        if (!stage_row(staging, &row))
            return MARVEL_PROFILE_TAIL_STAGE_REFUSED;
        for (int32_t j = 0; j < challenge_count; ++j) {
            MarvelProfileV7TailRow challenge = {0};
            challenge.kind = MARVEL_PROFILE_TAIL_STAGE_CHALLENGE;
            challenge.index = (size_t)i;
            challenge.nested_index = (size_t)j;
            if (!r->read_guid_bytes(ctx, &challenge.value.guid))
                return MARVEL_PROFILE_TAIL_BAD_READ;
            if (!stage_row(staging, &challenge))
                return MARVEL_PROFILE_TAIL_STAGE_REFUSED;
        }
        bool duplicate;
        if (!check_story_key(staging, row.text, &duplicate))
            return MARVEL_PROFILE_TAIL_STAGE_REFUSED;
        if (duplicate)
            return MARVEL_PROFILE_TAIL_DUPLICATE_STAGE;
    }

    MarvelProfileV7StoryTail out = {0};
    if (!r->i64(ctx, &out.utc_ticks) || !read_text(b, &out.last_story_stage_played))
        return MARVEL_PROFILE_TAIL_BAD_READ;

    const MarvelProfileV7TailRowKind kinds[] = {
        MARVEL_PROFILE_TAIL_CUBE_ID,
        MARVEL_PROFILE_TAIL_VAULT_GUID,
        MARVEL_PROFILE_TAIL_CORPS_GUID
    };
    for (size_t section = 0; section < sizeof(kinds) / sizeof(*kinds); ++section) {
        if (!b->i32(ctx, &count))
            return MARVEL_PROFILE_TAIL_BAD_READ;
        for (int32_t i = 0; i < count; ++i) {
            MarvelProfileV7TailRow row = {0};
            row.kind = kinds[section];
            row.index = (size_t)i;
            if (!read_text(b, &row.text))
                return MARVEL_PROFILE_TAIL_BAD_READ;
            if (row.kind != MARVEL_PROFILE_TAIL_CUBE_ID &&
                !r->parse_guid_text(ctx, row.text, &row.value.guid))
                return MARVEL_PROFILE_TAIL_BAD_TEXT_GUID;
            if (!stage_row(staging, &row))
                return MARVEL_PROFILE_TAIL_STAGE_REFUSED;
        }
    }

    if (!b->i32(ctx, &out.custom_profile_version) || !b->i32(ctx, &count))
        return MARVEL_PROFILE_TAIL_BAD_READ;
    for (int32_t i = 0; i < count; ++i) {
        MarvelProfileV7TailRow row = {0};
        row.kind = MARVEL_PROFILE_TAIL_CUSTOM_SETTING;
        row.index = (size_t)i;
        if (!read_text(b, &row.text) || !b->u8(ctx, &row.value.setting.value))
            return MARVEL_PROFILE_TAIL_BAD_READ;
        if (!r->parse_custom_setting(ctx, row.text, &row.value.setting.recognized,
                                     &row.value.setting.index))
            return MARVEL_PROFILE_TAIL_BAD_CUSTOM_SETTING;
        if (row.value.setting.recognized &&
            (row.value.setting.index < 0 || row.value.setting.index >= 11))
            return MARVEL_PROFILE_TAIL_BAD_CUSTOM_SETTING;
        if (!stage_row(staging, &row))
            return MARVEL_PROFILE_TAIL_STAGE_REFUSED;
    }

    if (!r->at_exact_end(ctx))
        return MARVEL_PROFILE_TAIL_NOT_EXACT_END;
    *tail = out;
    return MARVEL_PROFILE_TAIL_FIELDS_AT_EXACT_END;
}
