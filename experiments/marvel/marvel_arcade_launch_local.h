#ifndef MARVEL_ARCADE_LAUNCH_LOCAL_H
#define MARVEL_ARCADE_LAUNCH_LOCAL_H

#include "marvel_arcade_modifiers.h"

typedef enum {
    MARVEL_ARCADE_LOCAL_NO_ACTION = 0,
    MARVEL_ARCADE_LOCAL_PREFIX_APPLIED,
    MARVEL_ARCADE_LOCAL_STAGE_HANDOFF_APPLIED,
    MARVEL_ARCADE_LOCAL_UNAVAILABLE,
    MARVEL_ARCADE_LOCAL_INCOMPLETE
} MarvelArcadeLocalResult;

typedef struct {
    void *owner;
    /* After actual edit Leave's focus clear and description hide. A zero
     * save is a known no-typed-save path, not a fallback. */
    bool (*get_typed_local_save)(void *, uint64_t *profile);
    bool (*get_modifiers_changed)(void *, bool *);
    bool (*get_menu_row_value)(void *, int32_t index, int32_t *);
    bool (*set_local_profile_value)(void *, int32_t index, int32_t);
    bool (*copy_local_profile_to_active)(void *);
    bool (*set_save_disabled)(void *, uint64_t profile, bool);
    bool (*request_save)(void *, uint64_t profile, bool);
} MarvelArcadeLocalEditOps;

/* Prefix only. Prefix applied does not finish StateEditModifiers.Leave,
 * clear its dirty flag, serialize/send a message or prove persistence. */
MarvelArcadeLocalResult marvel_arcade_apply_local_edit_prefix(
    const MarvelArcadeLocalEditOps *);

/* Neutral copy of the three authored ordinal values, not a cooker. */
typedef struct {
    int32_t easy, normal, hard;
} MarvelArcadeContinues;

typedef struct {
    void *owner;
    bool (*copy_local_profile_to_active)(void *);
    /* Real CurrentStageData=null setter includes uninitializing its old stage. */
    bool (*clear_current_stage)(void *);
    bool (*get_authored_arcade_continues)(void *, MarvelArcadeContinues *);
    bool (*get_active_arcade_difficulty)(void *, int32_t *);
    bool (*set_session_continues)(void *, int32_t);
    bool (*registered_player_count)(void *, size_t *);
    bool (*registered_player_at)(void *, size_t, uint64_t *participant);
    bool (*reset_registered_arcade_player)(void *, uint64_t participant);
    /* Existing typed local stage owner, includes actual local save/context
     * effects. This interface asks for no network service or packet path. */
    bool (*switch_local_stage)(void *, uint64_t stage, bool play_intro, bool reset_arcade);
    bool (*stop_character_select_vo)(void *);
} MarvelArcadeLocalLaunchOps;

/* Arcade, already accepted by real owner. Actual StageList.GetStageDataByName
 * outcome is leased, not inferred from Stage_01. Does not alter mode, accept
 * input, load title, register players, or implement save/network machinery. */
MarvelArcadeLocalResult marvel_arcade_handoff_local_stage(
    const MarvelArcadeLocalLaunchOps *, uint64_t resolved_stage);

#endif
