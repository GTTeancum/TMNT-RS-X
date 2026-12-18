#ifndef MARVEL_COOKED_STAGE_LIST_H
#define MARVEL_COOKED_STAGE_LIST_H
#include "cooked_scene_read.h"

typedef struct MarvelCookedStageRow {
    int32_t index, score_reward;
    bool game_stage, has_character_specific_ending, is_last_level, skip_generic_intro_vo;
    float post_boss_result_delay;
    MarvelCookedBytes name, location_name, intro, general_ending, next_stages;
    MarvelCookedBytes recommended_hero_internal_names, prerequisites, title_card_vo, cosmic_cube_id;
    /* Ordered raw length-prefixed room keys, beginning after room count. */
    MarvelCookedBytes rooms;
    size_t room_count, challenge_count;
} MarvelCookedStageRow;

typedef enum MarvelCookedStageChallengeType {
    MARVEL_STAGE_CHALLENGE_BREAKABLE_SPAWNER, MARVEL_STAGE_CHALLENGE_DRONE_DETECT,
    MARVEL_STAGE_CHALLENGE_PATH_SELECTION, MARVEL_STAGE_CHALLENGE_AVOID_ATTACK,
    MARVEL_STAGE_CHALLENGE_BREAKABLE_DEATH, MARVEL_STAGE_CHALLENGE_MULTI_HIT,
    MARVEL_STAGE_CHALLENGE_DEFEAT_ENEMIES, MARVEL_STAGE_CHALLENGE_SPECIAL_ATTACK,
    MARVEL_STAGE_CHALLENGE_TOSSED_IN_PIT, MARVEL_STAGE_CHALLENGE_PERFORM_HIT
} MarvelCookedStageChallengeType;

typedef struct MarvelCookedStageChallenge {
    MarvelCookedStageChallengeType kind;
    MarvelCookedGuid id;
    int32_t count;
    MarvelCookedBytes cosmic_cube_reward, title, title_completed, title_failed, title_update;
    MarvelCookedBytes attack_name, character, specific_section, target_scene;
    /* Exact typed elements, no count prefix; accessor below yields GUID pair. */
    MarvelCookedBytes attacks, targets;
    size_t attack_count, target_count;
} MarvelCookedStageChallenge;

typedef struct MarvelCookedStageAttackRef {
    MarvelCookedGuid indexed,id;
} MarvelCookedStageAttackRef;

typedef struct MarvelCookedStageListOps {
    void *ctx;
    /* Each challenge belongs to its explicit authored stage row and challenge
     * ordinal; stage callback comes after that row's nested children. */
    bool (*challenge)(void *,size_t,size_t,const MarvelCookedStageChallenge *);
    bool (*stage)(void *,size_t,const MarvelCookedStageRow *);
} MarvelCookedStageListOps;

typedef enum MarvelCookedStageListResult {
    MARVEL_STAGE_LIST_OK,MARVEL_STAGE_LIST_MALFORMED,MARVEL_STAGE_LIST_UNSUPPORTED,
    MARVEL_STAGE_LIST_REJECTED,MARVEL_STAGE_LIST_NOT_FOUND
} MarvelCookedStageListResult;

typedef struct MarvelCookedStageListIssue {
    size_t at;
    MarvelCookedBytes unsupported_tag;
} MarvelCookedStageListIssue;

/* Whole cooked payload. Callbacks may stage zero-copy borrowed data; discard
 * their updates on any failure. No stage rows are looked up by a payload scan. */
MarvelCookedStageListResult marvel_cooked_stage_list_read(MarvelCookedBytes,const MarvelCookedStageListOps *,
                                                        MarvelCookedStageListIssue *);
MarvelCookedStageListResult marvel_cooked_stage_list_find(MarvelCookedBytes,MarvelCookedBytes name,
                                                        MarvelCookedStageRow *,MarvelCookedStageListIssue *);
bool marvel_cooked_stage_room_at(const MarvelCookedStageRow *,size_t,MarvelCookedBytes *);
bool marvel_cooked_stage_challenge_attack_at(const MarvelCookedStageChallenge *,size_t,MarvelCookedStageAttackRef *);
bool marvel_cooked_stage_challenge_target_at(const MarvelCookedStageChallenge *,size_t,MarvelCookedBytes *);

#endif
