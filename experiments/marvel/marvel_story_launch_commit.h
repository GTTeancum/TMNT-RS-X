#ifndef MARVEL_STORY_LAUNCH_COMMIT_H
#define MARVEL_STORY_LAUNCH_COMMIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    MARVEL_STORY_NORMAL_CONFIRMED,
    MARVEL_STORY_PROLOGUE_CONFIRMED
} MarvelStoryLaunchRoute;

typedef enum { MARVEL_STORY_CONTEXT_STAGE, MARVEL_STORY_CONTEXT_CUTSCENE }
    MarvelStoryContext;

typedef struct {
    uint64_t handle;      /* Real verified StageData; zero is never a target. */
    const char *intro;    /* Borrowed immutable authored Intro, can be null. */
    bool is_prologue;     /* Actual authored StageData.IsPrologue. */
} MarvelStoryLaunchStage;

typedef enum {
    MARVEL_STORY_LAUNCH_REJECTED,   /* No effects attempted. */
    MARVEL_STORY_LAUNCH_INCOMPLETE, /* An effect was attempted; do not replay. */
    MARVEL_STORY_LAUNCH_DISPATCHED  /* Context requested, not loaded/persisted. */
} MarvelStoryLaunchResult;

typedef struct {
    /* Read actual registered participant order. Zero save is only an actual
     * null or non-PlayerSave row; false denotes unavailable and rejects. The
     * same underlying PlayerSave object MUST have the same opaque identity. */
    bool (*registered_count)(void *, size_t *);
    bool (*registered_save)(void *, size_t index, uint64_t *save);
    bool (*set_last_stage_played)(void *, uint64_t save, uint64_t stage);
    bool (*set_save_disabled)(void *, uint64_t save, bool disabled);
    bool (*request_save)(void *, uint64_t save);
    bool (*set_current_stage)(void *, uint64_t stage);
    /* Write CutscenesToLoad = [intro], then NextContext = Stage. */
    bool (*set_single_intro_then_stage)(void *, const char *intro);
    /* Real black fade, add=false, fadeOutMusic=true, not an immediate load. */
    bool (*switch_context_black)(void *, MarvelStoryContext, float seconds,
                                 bool add, bool fade_out_music);
    bool (*remove_local_guests)(void *);
    bool (*disconnect)(void *, bool transition);
    bool (*get_is_host)(void *, bool *);
    /* Existing PacketManager msg17, actual stage, reliable=true, automatic
     * recipient list; this can resolve to stock offline transport behavior. */
    bool (*issue_stage_17)(void *, uint64_t stage, bool play_intro,
                           bool reset_arcade_players);
} MarvelStoryLaunchOps;

/* Scope: exact Story StageList.SwitchToStage inner effect order, after the
 * caller resolved the actual stage and confirmed the proper distinct route.
 * Both routes use playIntro=true, resetArcadePlayers=false. Caller owns
 * readiness, actual save/profile services and the outer context's effects.
 * scratch receives only unique live save identities, in stock order. */
MarvelStoryLaunchResult marvel_story_launch_commit(
    const MarvelStoryLaunchOps *, void *owner, MarvelStoryLaunchRoute,
    const MarvelStoryLaunchStage *, uint64_t *scratch, size_t capacity);

#endif
