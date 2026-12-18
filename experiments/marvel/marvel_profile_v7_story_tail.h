#ifndef MARVEL_PROFILE_V7_STORY_TAIL_H
#define MARVEL_PROFILE_V7_STORY_TAIL_H

#include "marvel_profile_v7_hero_section.h"

/* These are bytes in .NET Guid.ToByteArray order, not native struct layout
 * or network byte order. The provider implements actual Guid(string) parse. */
typedef struct { uint8_t bytes[16]; } MarvelProfileDiskGuid;

typedef struct {
    const MarvelProfileV7Reader *base;
    bool (*i64)(void *, int64_t *);
    bool (*single_bits)(void *, uint32_t *);
    bool (*read_guid_bytes)(void *, MarvelProfileDiskGuid *);
    bool (*parse_guid_text)(void *, MarvelProfileHeroText, MarvelProfileDiskGuid *);
    /* Equivalent to Enum.TryParse<CustomGameSetting>; false means
     * provider failure; true + recognized=false is normal skipped setting. */
    bool (*parse_custom_setting)(void *, MarvelProfileHeroText, bool *recognized,
                                 int32_t *index);
    bool (*at_exact_end)(void *);
} MarvelProfileV7StoryReader;

typedef enum {
    MARVEL_PROFILE_TAIL_STAGE,
    MARVEL_PROFILE_TAIL_STAGE_CHALLENGE,
    MARVEL_PROFILE_TAIL_CUBE_ID,
    MARVEL_PROFILE_TAIL_VAULT_GUID,
    MARVEL_PROFILE_TAIL_CORPS_GUID,
    MARVEL_PROFILE_TAIL_CUSTOM_SETTING
} MarvelProfileV7TailRowKind;

typedef struct {
    MarvelProfileV7TailRowKind kind;
    size_t index;        /* Stage or outer section index. */
    size_t nested_index; /* Challenge index within its stage only. */
    MarvelProfileHeroText text; /* Stage, cube, GUID spelling, or setting. */
    union {
        struct {
            int32_t completions;
            int32_t best_score;
            uint32_t binary32_time_bits;
            size_t challenge_count;
        } stage;
        MarvelProfileDiskGuid guid;
        struct {
            bool recognized;
            int32_t index; /* Only valid if recognized. */
            uint8_t value;
        } setting;
    } value;
} MarvelProfileV7TailRow;

typedef struct {
    int64_t utc_ticks;
    MarvelProfileHeroText last_story_stage_played;
    int32_t custom_profile_version; /* Stock reads it but does not dispatch on it. */
} MarvelProfileV7StoryTail;

typedef enum {
    MARVEL_PROFILE_TAIL_FIELDS_AT_EXACT_END = 0,
    MARVEL_PROFILE_TAIL_BAD_INPUT,
    MARVEL_PROFILE_TAIL_BAD_READ,
    MARVEL_PROFILE_TAIL_BAD_TEXT_GUID,
    MARVEL_PROFILE_TAIL_STAGE_REFUSED,
    MARVEL_PROFILE_TAIL_DUPLICATE_STAGE,
    MARVEL_PROFILE_TAIL_BAD_CUSTOM_SETTING,
    MARVEL_PROFILE_TAIL_NOT_EXACT_END
} MarvelProfileV7StoryTailResult;

/* Only call with same reader/cursor after successful v7 hero section.
 * Rows delivered in decoded file order with no live service mutations.
 * The stage callback must only buffer/capacity-check, never publish, also
 * on failure. check_story_key runs after its complete StageCompletionInfo
 * payload and must check/reserve the exact string key against prior entries
 * for this staged dictionary; true+duplicate denotes source Add failure.
 * Text leases must outlive this staging. Success means bounded
 * projection alone reached its exact end, not that the full SaveGame is valid. */
MarvelProfileV7StoryTailResult marvel_profile_v7_read_story_tail(
    const MarvelProfileV7StoryReader *reader,
    bool (*stage_row)(void *, const MarvelProfileV7TailRow *),
    bool (*check_story_key)(void *, MarvelProfileHeroText, bool *duplicate),
    void *staging_context, MarvelProfileV7StoryTail *tail);

#endif
