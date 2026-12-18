#ifndef MARVEL_STAGE01_BOOT_H
#define MARVEL_STAGE01_BOOT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint64_t MarvelStage01Id;

typedef struct MarvelStage01Object {
    MarvelStage01Id id; /* existing generation-aware runtime object, never a row number */
    const char *guid, *name, *native_class;
    const char *template_path;
    unsigned child_count;
    bool saveable, start_active;
} MarvelStage01Object;

typedef struct MarvelStage01WorldData {
    const char *main_path, *serialized_base_path, *playfield_path, *hud_class, *music;
    unsigned group_count, activation_groups;
    unsigned playfield_version, playfield_layers;
    bool cooked, is_3d, spawner_enabled_on_start;
} MarvelStage01WorldData;

typedef enum MarvelStage01Step {
    MARVEL_NY_STAGE_CONTEXT_INIT, /* base Context.Init, consume CurrentStageData, clear old room lists */
    MARVEL_NY_UNLOAD_SCENE, MARVEL_NY_LOAD_SCENE, /* actual typed load, setter loads authored Playfield */
    MARVEL_NY_ATTACH_ROOM_INFO,
    MARVEL_NY_SCENE_INIT_PREAMBLE, /* active Scene, flatten, native views/Context/collision/pool init */
    MARVEL_NY_REGISTRY_CLEAR,
    MARVEL_NY_PLAYFIELD_INIT, /* stock overlay insert, forward layer Init/visibility/tile/height setup */
    MARVEL_NY_HUD_INIT_AND_DEVICE_HOOK,
    MARVEL_NY_SCENE_RESET_PREAMBLE, /* through active pointer, immediately before registry clear */
    MARVEL_NY_GROUPS_AND_HUD_RESET,
    MARVEL_NY_PLAYFIELD_RESET, /* actual distinct reverse Reset, reverse PostReset, visibility */
    MARVEL_NY_SCENE_RESET_TAIL, /* damage/collision/scene reset, real guarded SpawnPlayers, camera/HUD */
    MARVEL_NY_SCENE_LATCH_CAMERAS_INFO_INIT, /* initialized=true, UpdateCameras, SceneInfo.Init */
    MARVEL_NY_REGISTER_FIRST_ROOM, /* path, SceneID=0, append sole room */
    MARVEL_NY_LOSE_FOCUS,
    MARVEL_NY_STAGE_RESET_PREAMBLE, /* Context.Reset, OnBeforeResetStage, clear switch/exit fields */
    MARVEL_NY_SWITCH_ACTIVE_NO_FOCUS, /* active scene, adjust cameras, groups */
    MARVEL_NY_REGAIN_FOCUS_PREFIX, /* Context.RegainFocus only */
    MARVEL_NY_REGAIN_FOCUS_TAIL, /* HUD.RegainFocus, real Playfield.PostTick(0), Room.RegainFocus */
    MARVEL_NY_STAGE_RESET_TAIL /* initialize VO latch from actual host/skip flag, set presence */
} MarvelStage01Step;

typedef enum MarvelStage01ActorOp {
    MARVEL_NY_ATTACH_REGISTRY, /* native set_Scene, including registry Register */
    MARVEL_NY_ACTOR_REGAIN_FOCUS, MARVEL_NY_ACTOR_POST_REGAIN_FOCUS
} MarvelStage01ActorOp;

typedef struct MarvelStage01Ops {
    void *world;
    /* True means the requested native operation really completed. These steps
     * are phase-specific, so do not call the full Scene.Init/Reset/etc twice.
     * For UNLOAD, LOAD, REGISTER_FIRST_ROOM path is the authored room. */
    bool (*step)(void *, MarvelStage01Step, const char *path);
    bool (*describe)(void *, MarvelStage01WorldData *);
    size_t (*object_count)(void *);
    bool (*object_at)(void *, size_t, MarvelStage01Object *);
    bool (*actor)(void *, MarvelStage01ActorOp, MarvelStage01Id);
    /* Stock StageRoom.Entrances[object.Name] update and first entrance as default. */
    bool (*entrance)(void *, MarvelStage01Id, const char *name, bool is_default);
    /* Attach the two per-camera-block implementations to the existing objects.
     * Runs after original authored objects are bound and before their Init;
     * must not invoke Init/Reset, dispatch #35/#36, append or reorder anything. */
    bool (*bind_hooks)(void *, MarvelStage01Id intro, MarvelStage01Id city,
                       MarvelStage01Id camera, MarvelStage01Id waypoint,
                       MarvelStage01Id room_intro, MarvelStage01Id first_cast_target);
} MarvelStage01Ops;

typedef struct MarvelStage01Boot {
    bool native_initialized, focused, failed;
    MarvelStage01Step failed_step;
    MarvelStage01Id intro, city, camera, waypoint, room_intro, first_cast_target;
} MarvelStage01Boot;

extern const char marvel_stage01_scene_path[];
extern const char marvel_stage01_illustration_path[];

/* Call as true native Stage.Init after StageList/CutsceneContext has handed
 * off to Stage for local, non-prologue Story. The caller owns that transition;
 * in particular this seam does not advance or skip the chapter illustration. */
bool marvel_stage01_boot(MarvelStage01Boot *, const MarvelStage01Ops *);
/* Call as true native Stage.Reset following the initial Init above. */
bool marvel_stage01_first_focus(MarvelStage01Boot *, const MarvelStage01Ops *);

#endif
