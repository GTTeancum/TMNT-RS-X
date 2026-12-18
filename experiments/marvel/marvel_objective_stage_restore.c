#include "marvel_objective_stage_restore.h"

static void mark(MarvelObjectiveStageRestoreIssue *i,MarvelObjectiveStageRestorePhase p,size_t slot)
{
    if(i) *i=(MarvelObjectiveStageRestoreIssue){p,slot};
}

MarvelObjectiveStageRestoreStatus marvel_reset_restore_bound_objectives(bool selected_marvel_story,
    const MarvelObjectiveStageBinding *binding,const MarvelExtObjectiveStage *stage,
    Challenges *native,const MarvelObjectiveStageRestoreOps *ops,MarvelObjectiveStageRestoreIssue *issue)
{
    mark(issue,MARVEL_OBJECTIVE_RESTORE_PREFLIGHT,SIZE_MAX);
    if(!selected_marvel_story) return MARVEL_OBJECTIVE_RESTORE_NOT_SELECTED;
    if(!binding||!stage||stage!=binding->stage||!native||native!=binding->owner||
       !binding->resources||native->count<0||(size_t)native->count!=binding->count||
       binding->count>CHALLENGE_MAX||binding->count!=stage->objectives.count||!ops||
       !ops->reset_owned_slot||!ops->local_host_save||!ops->saved_objective||
       !ops->restore_owned_slot||!ops->restore_cube)
        return MARVEL_OBJECTIVE_RESTORE_INVALID_BINDING;
    MarvelExtBytes key;
    if(!marvel_ext_text_at(binding->resources->text,stage->stage_key,&key)||!key.size)
        return MARVEL_OBJECTIVE_RESTORE_INVALID_BINDING;
    const MarvelExtObjective *row[CHALLENGE_MAX];
    MarvelExtBytes cube[CHALLENGE_MAX];
    int32_t count[CHALLENGE_MAX];
    for(size_t k=0;k<binding->count;++k) {
        mark(issue,MARVEL_OBJECTIVE_RESTORE_PREFLIGHT,k);
        row[k]=marvel_objective_stage_slot(binding,stage,native,k,&native->items[k]);
        if(!row[k]||!marvel_ext_text_at(binding->resources->text,row[k]->reward_cube,&cube[k]))
            return MARVEL_OBJECTIVE_RESTORE_INVALID_BINDING;
        count[k]=row[k]->count;
        if(row[k]->kind==MARVEL_EXT_OBJECTIVE_BREAKABLE_DEATH&&row[k]->targets.count) {
            if(row[k]->targets.count>INT32_MAX||!binding->resources->targets||
               !marvel_ext_objective_range(row[k]->targets,binding->resources->target_count))
                return MARVEL_OBJECTIVE_RESTORE_INVALID_BINDING;
            count[k]=(int32_t)row[k]->targets.count;
        }
    }
    /* GameStageData.ResetChallenges walks the entire list before any save read. */
    for(size_t k=0;k<binding->count;++k) {
        mark(issue,MARVEL_OBJECTIVE_RESTORE_RESET_SLOT,k);
        if(!ops->reset_owned_slot(ops->ctx,native,&native->items[k],row[k],count[k]))
            return MARVEL_OBJECTIVE_RESTORE_OWNER_ERROR;
    }
    mark(issue,MARVEL_OBJECTIVE_RESTORE_HOST_SAVE,SIZE_MAX);
    void *profile=NULL;
    if(!ops->local_host_save(ops->ctx,&profile)) return MARVEL_OBJECTIVE_RESTORE_OWNER_ERROR;
    if(profile) for(size_t k=0;k<binding->count;++k) {
        bool present=false;
        mark(issue,MARVEL_OBJECTIVE_RESTORE_FIND_SAVED,k);
        if(!ops->saved_objective(ops->ctx,profile,key,row[k]->id,&present))
            return MARVEL_OBJECTIVE_RESTORE_OWNER_ERROR;
        if(!present) continue;
        mark(issue,MARVEL_OBJECTIVE_RESTORE_SILENT_COMPLETE,k);
        if(!ops->restore_owned_slot(ops->ctx,native,&native->items[k],row[k]))
            return MARVEL_OBJECTIVE_RESTORE_OWNER_ERROR;
        mark(issue,MARVEL_OBJECTIVE_RESTORE_REWARD,k);
        if(!ops->restore_cube(ops->ctx,profile,cube[k])) return MARVEL_OBJECTIVE_RESTORE_OWNER_ERROR;
    }
    mark(issue,MARVEL_OBJECTIVE_RESTORE_FINISHED,SIZE_MAX);
    return MARVEL_OBJECTIVE_RESTORE_OK;
}
