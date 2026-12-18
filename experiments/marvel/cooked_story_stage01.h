#ifndef MARVEL_COOKED_STORY_STAGE01_H
#define MARVEL_COOKED_STORY_STAGE01_H

#include "cooked_boot_settings.h"
#include "cooked_game_settings.h"
#include "cooked_stage_list.h"
#include "cooked_stage01_actions.h"
#include "cooked_stage01_content.h"
#include "stage01_roster.h"

typedef struct MarvelNYStoryBuffer {
    uint8_t *data;
    size_t size;
} MarvelNYStoryBuffer;
typedef struct MarvelNYStoryBuffers {
    MarvelNYStoryBuffer engine, menu, game, stages, illustration;
    MarvelStage01NativeBuffers native;
} MarvelNYStoryBuffers;

typedef struct MarvelNYStoryGlobals {
    MarvelCookedBootEngineSettings engine;
    MarvelCookedBootMenuSettings menu;
    MarvelCookedStage01Globals game;
    MarvelCookedBytes stages;
} MarvelNYStoryGlobals;

typedef struct MarvelNYStorySelection {
    MarvelStage01Id seat;
    unsigned eligible_seats,hero_limit,current_hero;
    int32_t story_difficulty;
    bool story,local,connected,confirmed,prologue;
    MarvelCookedBytes stage_name; /* from the real confirmed Stage selection */
    MarvelNYHeroData heroes[2];  /* real CharacterInfo and palette slots */
} MarvelNYStorySelection;

typedef enum MarvelNYStoryContext {
    MARVEL_NY_STORY_ILLUSTRATION, MARVEL_NY_STORY_STAGE
} MarvelNYStoryContext;
typedef struct MarvelNYStorySwitch {
    MarvelNYStoryContext target;
    float duration;
    uint8_t rgba[4];
    bool transition_flag,fade_out_music;
} MarvelNYStorySwitch;

typedef struct MarvelNYStoryIllustrationView {
    bool active,done,hold_to_skip_triggered;
} MarvelNYStoryIllustrationView;

typedef struct MarvelNYStoryOps {
    void *ctx;
    MarvelCookedFileOps files;
    MarvelCookedGameSettingsOps game_defs;
    MarvelCookedStageListOps stage_defs;
    MarvelCookedCutsceneOps illustration_defs;
    MarvelCookedSceneOps scene_defs;
    MarvelCookedPlayfieldOps field_defs;
    MarvelNYCatalogOps catalog;
    MarvelStage01Ops world;

    /* Commit fully read reset/setup assets and exact native StageData catalog. */
    bool (*adopt_globals)(void *,const MarvelNYStoryGlobals *);
    /* Observe current real catalog Setup, not whether it merely has rows. */
    bool (*catalog_prepared)(void *,bool *);
    bool (*observe_selection)(void *,MarvelStage01Id,MarvelNYStorySelection *);
    bool (*lookup_native_stage)(void *,const MarvelCookedStageRow *,MarvelStage01Id *);
    bool (*copy_local_custom_profile_to_active)(void *);
    /* Each unique player save: SetLastStagePlayed(stage), SaveDisabled=false,
     * RequestSave=true. Forward real deduplicated save order. */
    bool (*mark_unique_player_saves)(void *,MarvelStage01Id);
    bool (*set_current_stage)(void *,MarvelStage01Id);
    bool (*native_is_host)(void *,bool *); /* sampled at the actual conditional branch */
    bool (*stage_switch_host_notice)(void *,MarvelStage01Id,bool play_intro,bool reset_arcade);
    bool (*stop_character_select_vo_bus)(void *);
    /* Configure one CutsceneContext entry, next context actual Stage. */
    bool (*set_illustration_entry)(void *,MarvelCookedBytes);
    /* Nonzero ticket must identify this real queued transition, not a time estimate. */
    bool (*request_context)(void *,const MarvelNYStorySwitch *,MarvelStage01Id *);
    bool (*owns_entered_context)(void *,MarvelNYStoryContext,MarvelStage01Id ticket,MarvelStage01Id context);

    /* Called at genuine CutsceneContext.Init. Prefix owns MenuContext and dialog init. */
    bool (*illustration_init_prefix)(void *,MarvelStage01Id context);
    /* Adopt fully decoded definitions into the real player. Set NetworkHostSynched=false,
     * StartOnReset=false, CanStartWithoutAuthority=true then initialize player/hold control. */
    bool (*illustration_adopt_and_init)(void *,MarvelStage01Id,MarvelCookedBytes path,bool,bool,bool);
    /* Native reset body: menu+dialog, actor Reset then Active=true, CutsceneIndex=0,
     * HoldToSkip.Reset and _endCalled=false. */
    bool (*illustration_reset)(void *,MarvelStage01Id);
    /* Read the same live context/actor after menu/dialog/player/HoldToSkip Tick,
     * but before the completion branch. Never call full CutsceneContext.Tick here. */
    bool (*observe_illustration_tail)(void *,MarvelStage01Id,MarvelNYStoryIllustrationView *);
    /* A real global #20, with CinematicDoneMessageExtraInfo authored key. */
    bool (*send_cinematic_done_20)(void *,MarvelCookedBytes);
    bool (*set_illustration_index)(void *,MarvelStage01Id,unsigned);
    /* _endCalled=true and AllowAnyButtonToSkip=false persist on the actual context. */
    bool (*latch_illustration_end)(void *,MarvelStage01Id);
    bool (*illustration_switch_callback)(void *,MarvelStage01Id); /* valid no-op when absent */
    bool (*illustration_end_host_notice)(void *,MarvelStage01Id); /* source packet 14 */
    bool (*illustration_end_fade_out_music)(void *,bool *); /* native _fadeOutMusicEnd */

    /* Actual Stage.Load at old world step: loader already consumed Scene +
     * owned Playfield into staged native definitions. Construct/install exact
     * native roots here. Other Stage01Ops steps still belong to world. */
    bool (*adopt_loaded_room)(void *,MarvelStage01Id stage,MarvelCookedBytes room,
                              const MarvelStage01NativeContent *);
} MarvelNYStoryOps;

typedef enum MarvelNYStoryPhase {
    MARVEL_NY_STORY_EMPTY, MARVEL_NY_STORY_READY, MARVEL_NY_STORY_WAIT_ILLUSTRATION,
    MARVEL_NY_STORY_ILLUSTRATION_INITIALIZED, MARVEL_NY_STORY_PLAY_ILLUSTRATION,
    MARVEL_NY_STORY_WAIT_STAGE, MARVEL_NY_STORY_STAGE_INITIALIZED,
    MARVEL_NY_STORY_FOCUSED, MARVEL_NY_STORY_FAILED
} MarvelNYStoryPhase;

typedef enum MarvelNYStoryFault {
    MARVEL_NY_STORY_NO_FAULT, MARVEL_NY_STORY_SOURCE_INPUT,
    MARVEL_NY_STORY_ENGINE_FILE, MARVEL_NY_STORY_ENGINE_DATA,
    MARVEL_NY_STORY_MENU_FILE, MARVEL_NY_STORY_MENU_DATA,
    MARVEL_NY_STORY_GLOBAL_FILE, MARVEL_NY_STORY_GLOBAL_DATA,
    MARVEL_NY_STORY_STAGE_FILE, MARVEL_NY_STORY_STAGE_DATA,
    MARVEL_NY_STORY_CATALOG, MARVEL_NY_STORY_SELECTION, MARVEL_NY_STORY_CONTEXT,
    MARVEL_NY_STORY_ILLUSTRATION_FILE, MARVEL_NY_STORY_ILLUSTRATION_DATA,
    MARVEL_NY_STORY_NATIVE_ROOM, MARVEL_NY_STORY_NATIVE_STEP
} MarvelNYStoryFault;

typedef struct MarvelNYStoryStartup {
    MarvelNYStoryPhase phase;
    MarvelNYStoryFault fault;
    MarvelCookedContentStatus file_status;
    MarvelCookedGameSettingsResult global_status;
    MarvelCookedGameSettingsIssue global_issue;
    MarvelCookedStageListResult stage_status;
    MarvelCookedStageListIssue stage_issue;
    MarvelCookedActionResult illustration_status;
    MarvelCookedActionIssue illustration_issue;
    MarvelStage01ContentFailure content_failure;
    MarvelNYStoryGlobals globals;
    MarvelCookedStageRow stage;
    MarvelCookedBytes room, illustration_payload;
    MarvelStage01Id seat,native_stage,ticket,context;
    int32_t story_difficulty;
    MarvelStage01Boot boot;
    MarvelStage01NativeContent world_content;
    const MarvelNYStoryOps *ops;
    const MarvelNYStoryBuffers *buffers;
} MarvelNYStoryStartup;

/* All objects and buffers remain alive for this startup and the owner world.
 * Start zeroed. Reentrant lifecycle callbacks are unsupported. No gameplay,
 * I/O outputs, animation playback, synthetic observations or external actions. */
bool marvel_ny_story_prepare(MarvelNYStoryStartup *,const MarvelNYStoryOps *,const MarvelNYStoryBuffers *);
bool marvel_ny_story_confirmed(MarvelNYStoryStartup *,MarvelStage01Id selected_seat);
bool marvel_ny_story_illustration_init(MarvelNYStoryStartup *,MarvelStage01Id context);
bool marvel_ny_story_illustration_reset(MarvelNYStoryStartup *,MarvelStage01Id context);
bool marvel_ny_story_illustration_tail(MarvelNYStoryStartup *,MarvelStage01Id context);
bool marvel_ny_story_stage_init(MarvelNYStoryStartup *,MarvelStage01Id context);
bool marvel_ny_story_stage_reset(MarvelNYStoryStartup *,MarvelStage01Id context);

#endif
