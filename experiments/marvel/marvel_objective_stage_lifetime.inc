/* Source-only integration excerpt. The product owner supplies an already
 * bound stage plus exact, loader-validated live Scene/StageRoom pairs.
 * None of the pointers or strings below are allocated or inferred here. */
#include "marvel_objective_stage_bind.h"
#include "scene.h"

typedef struct MarvelObjectiveLiveRoom {
    const Scene *scene;
    MarvelExtBytes stage_room_path; /* exact StageRoom.ScenePath, not stage/.stg path */
} MarvelObjectiveLiveRoom;

typedef struct MarvelObjectiveStageLifetime {
    const MarvelObjectiveStageBinding *binding;
    const MarvelObjectiveLiveRoom *rooms; /* immutable until after unmount */
    size_t room_count;
    const Scene *active;
} MarvelObjectiveStageLifetime;

static inline const MarvelObjectiveLiveRoom *marvel_objective_live_room(
    const MarvelObjectiveStageLifetime *life,const Scene *scene)
{
    if(!life||!life->binding||!scene||!scene->story||
       scene->challenges!=life->binding->owner) return NULL;
    for(size_t i=0;i<life->room_count;++i)
        if(life->rooms[i].scene==scene) return &life->rooms[i];
    return NULL;
}

/* Caller mounts once, against the exact stage already selected/bound and
 * real current native Scene. Install matching native Challenge pointers
 * after successful owner preparation but before enabling product events. */
static inline bool marvel_objective_stage_mount(MarvelObjectiveStageLifetime *life,
    const MarvelObjectiveStageBinding *binding,const MarvelExtObjectiveStage *selected,
    const MarvelObjectiveLiveRoom *rooms,size_t room_count,const Scene *active)
{
    if(!life||life->binding||!binding||!binding->owner||!binding->resources||
       !selected||selected!=binding->stage||!rooms||!room_count||!active) return false;
    MarvelObjectiveStageLifetime candidate={binding,rooms,room_count,active};
    for(size_t i=0;i<room_count;++i) {
        const Scene *scene=rooms[i].scene;
        MarvelExtBytes path=rooms[i].stage_room_path;
        if(!scene||!scene->story||scene->challenges!=binding->owner||
           !path.data||!path.size) return false;
        for(size_t j=0;j<i;++j)
            if(rooms[j].scene==scene) return false;
    }
    if(!marvel_objective_live_room(&candidate,active)) return false;
    *life=candidate;
    return true;
}

/* At the actual native focus handoff: strictly after old LoseFocus, before
 * new RegainFocus. No reset/rebind or event is generated. */
static inline bool marvel_objective_stage_commit_room(MarvelObjectiveStageLifetime *life,
    const Scene *from,const Scene *to)
{
    if(!life||!from||life->active!=from||
       !marvel_objective_live_room(life,from)||!marvel_objective_live_room(life,to)) return false;
    life->active=to;
    return true;
}

/* Delegate from the actual trigger ops context; stage path is available only
 * while the event's Scene is the active registered typed room. */
static inline bool marvel_objective_stage_active_room(const MarvelObjectiveStageLifetime *life,
    const Scene *event_scene,bool *has_stage_room,MarvelExtBytes *path)
{
    if(!has_stage_room||!path) return false;
    *has_stage_room=false;
    *path=(MarvelExtBytes){0};
    if(!life||!life->binding||!event_scene||life->active!=event_scene) return false;
    const MarvelObjectiveLiveRoom *room=marvel_objective_live_room(life,event_scene);
    if(!room) return false;
    *has_stage_room=true;
    *path=room->stage_room_path;
    return true;
}

/* Same native thread, before freeRooms/levelFree or metadata storage release.
 * Caller first prevents new dispatch and detaches its owned consumer hooks. */
static inline void marvel_objective_stage_unmount(MarvelObjectiveStageLifetime *life)
{
    if(life) *life=(MarvelObjectiveStageLifetime){0};
}
