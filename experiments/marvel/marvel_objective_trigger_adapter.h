#ifndef MARVEL_OBJECTIVE_TRIGGER_ADAPTER_H
#define MARVEL_OBJECTIVE_TRIGGER_ADAPTER_H

#include "marvel_objective_event_adapter.h"

typedef enum MarvelObjectiveTriggerKind {
    MARVEL_OBJECTIVE_DRONE_ALERT,
    MARVEL_OBJECTIVE_BREAKABLE_SPAWNER_RELEASE,
    MARVEL_OBJECTIVE_ROOM_EXIT_ISSUED,
    MARVEL_OBJECTIVE_REAL_LEVEL_RESULT
} MarvelObjectiveTriggerKind;

typedef struct MarvelObjectiveTriggerEvent {
    MarvelObjectiveTriggerKind kind;
    bool has_mission_clear,mission_clear; /* only original level-result payload */
} MarvelObjectiveTriggerEvent;

typedef struct MarvelObjectiveTriggerOps {
    void *ctx;
    /* Read actual Scene.Active.SceneInfo as StageRoom. During a room-exit
     * event this is the room being left; never substitute the exit target. */
    bool (*active_room_path)(void *,Scene *,bool *has_stage_room,MarvelCookedBytes *);
    bool (*set_remaining)(void *,Scene *,Challenge *,const MarvelCookedStageChallenge *,int32_t);
    /* Direct original Completed setter, not RemainingCount=0 (which would
     * fail these negative objectives). Existing owner controls save/HUD. */
    bool (*complete)(void *,Scene *,Challenge *,const MarvelCookedStageChallenge *);
} MarvelObjectiveTriggerOps;

/* Exactly DroneDetect and BreakableSpawnerSpawn. Owner supplies real,
 * already-selected authored row and source publisher semantics in order.
 * Neither actor's state, scene progression nor an event listener lives here. */
MarvelObjectiveEventResult marvel_objective_dispatch_trigger(Scene *,Challenge *,
    const MarvelCookedStageChallenge *,const MarvelObjectiveTriggerOps *,
    const MarvelObjectiveTriggerEvent *);

#endif
