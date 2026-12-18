#ifndef MARVEL_EXTENSION_PROJECT_H
#define MARVEL_EXTENSION_PROJECT_H

/* PREP ONLY. Runtime consumes marvel_extension_records.h without this header. */
#include "marvel_extension_records.h"
#include "cooked_stage_list.h"
#include "cooked_stage01_roles.h"

typedef bool (*MarvelExtIntern)(void *,const uint8_t *,size_t,MarvelExtText *);

/* Text sink copies length-delimited bytes into the eventual add-on text area.
 * Caller supplies table locations/storage. Commit the entire resource only
 * after every native row projects; scratch/intern writes are provisional. */
bool marvel_project_objective_stage(const MarvelCookedStageRow *,uint32_t first,
    MarvelExtIntern,void *,MarvelExtObjectiveStage *);
bool marvel_project_objective(const MarvelCookedStageChallenge *,uint32_t attack_first,
    MarvelExtAttackRef *,size_t attack_capacity,uint32_t target_first,MarvelExtText *,size_t target_capacity,
    MarvelExtIntern,void *,MarvelExtObjective *);

typedef struct MarvelExtSpawnProjection {
    MarvelExtId *recipes;
    size_t capacity,expected,written;
    MarvelCookedGuid spawn_attack;
    MarvelCookedBytes custom_animation;
    bool list_seen,attack_seen,ignore_seen,direction_seen,animation_seen;
    bool ignore_move,use_direction;
} MarvelExtSpawnProjection;

/* Initialize with caller GUID scratch, then forward the entire verified Enemy
 * role field stream. Call finish only after the original reader accepts its
 * full row. No content-scan/template inference, no actor registration. */
bool marvel_project_spawn_field(void *,const MarvelCookedRoleField *);
bool marvel_project_spawn_owner(const MarvelExtSpawnProjection *,uint32_t owner_kind,
    MarvelCookedBytes container,uint32_t source_row,MarvelCookedGuid actor,
    uint32_t recipe_first,const MarvelCookedGuid *verified_legacy,
    MarvelExtIntern,void *,MarvelExtSpawnOwner *);

#endif
