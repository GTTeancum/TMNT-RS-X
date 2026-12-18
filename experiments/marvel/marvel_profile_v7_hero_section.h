#ifndef MARVEL_PROFILE_V7_HERO_SECTION_H
#define MARVEL_PROFILE_V7_HERO_SECTION_H

#include "marvel_profile_hero_rows.h"

/* Already opened/decrypted BIN record and real BinaryReader-equivalent
 * primitives. Each successful callback must advance. Text results must have
 * leased storage through reconciliation and common lossless encoding. */
typedef struct {
    void *context;
    bool (*i32)(void *, int32_t *);
    bool (*u8)(void *, uint8_t *);
    bool (*text)(void *, MarvelProfileHeroText *);
} MarvelProfileV7Reader;

typedef struct {
    int32_t actual_player_index;
    bool stats_and_achievements_enabled;
    bool leaderboard_singleton_present;
} MarvelProfileV7ReadContext;

typedef struct {
    MarvelProfileHeroText last_stage_played;
    MarvelProfileHeroText leaderboard_username;
    MarvelProfileHeroText player_name;
    uint8_t serialized_save_slot;
    bool accepted_eula;
    bool vibration;
    size_t hero_row_count;
} MarvelProfileV7HeroSection;

typedef enum {
    MARVEL_PROFILE_SECTION_OK = 0,
    MARVEL_PROFILE_SECTION_BAD_INPUT,
    MARVEL_PROFILE_SECTION_BAD_READ,
    MARVEL_PROFILE_SECTION_UNSUPPORTED_VERSION,
    MARVEL_PROFILE_SECTION_WRONG_PLAYER,
    MARVEL_PROFILE_SECTION_NO_SPACE
} MarvelProfileSectionResult;

/* Projection from true decoded record start through final HeroInfo row.
 * Leaves the cursor before the Story progress count, NOT at record EOF.
 * Does not materialize the preceding Stats/Leaderboard service state. The
 * actual complete profile owner still has to handle that and every tail, and
 * must not publish on success here alone. Leave all staged rows unpublished
 * on any failure; a failed reader may have moved. */
MarvelProfileSectionResult marvel_profile_v7_read_hero_section(
    const MarvelProfileV7Reader *reader,
    const MarvelProfileV7ReadContext *profile,
    MarvelProfileDecodedHeroRow *staged_rows, size_t row_capacity,
    MarvelProfileV7HeroSection *section);

#endif
