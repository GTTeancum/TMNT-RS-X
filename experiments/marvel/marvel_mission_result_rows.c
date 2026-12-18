#include "marvel_mission_result_rows.h"

MarvelResultRowStatus marvel_stage_eligible_mission_rows(MarvelMissionResultRoute route,
    const MarvelResultRosterOps *ops,MarvelResultRowSummary *out)
{
    if(route==MARVEL_MISSION_RESULT_NOT_SELECTED) return MARVEL_RESULT_ROWS_NOT_SELECTED;
    if(route!=MARVEL_MISSION_RESULT_LOCAL) return MARVEL_RESULT_ROWS_UNSUPPORTED_ROUTE;
    if(!out||!ops||!ops->registered_count||!ops->registered_at||!ops->hero_slot_count||
       !ops->hero_slot_used||!ops->eligible_fields||!ops->hero_total_xp||!ops->stage_row)
        return MARVEL_RESULT_ROWS_INVALID;
    size_t count=0;
    if(!ops->registered_count(ops->ctx,&count)) return MARVEL_RESULT_ROWS_OWNER_ERROR;
    MarvelResultRowSummary summary={0};
    int32_t best_score=-1;
    for(size_t i=0;i<count;++i) {
        const MarvelResultRegisteredPlayer *player=NULL;
        if(!ops->registered_at(ops->ctx,i,&player)) return MARVEL_RESULT_ROWS_OWNER_ERROR;
        if(!player) continue;
        size_t slots=0;
        if(!ops->hero_slot_count(ops->ctx,player,&slots)) return MARVEL_RESULT_ROWS_OWNER_ERROR;
        if(slots!=2) continue;
        bool used=false;
        if(!ops->hero_slot_used(ops->ctx,player,0,&used)) return MARVEL_RESULT_ROWS_OWNER_ERROR;
        if(!used) continue;
        used=false;
        if(!ops->hero_slot_used(ops->ctx,player,1,&used)) return MARVEL_RESULT_ROWS_OWNER_ERROR;
        if(!used) continue;

        MarvelResultEligibleRow row={0};
        if(!ops->eligible_fields(ops->ctx,player,&row.player)) return MARVEL_RESULT_ROWS_OWNER_ERROR;
        if(row.player.score>best_score) {
            best_score=row.player.score;
            summary.award_winner_player_id=row.player.player_id;
            summary.has_scored_winner=true;
        }
        int32_t xp=0;
        if(!ops->hero_total_xp(ops->ctx,player,0,&row.has_main_xp,&xp))
            return MARVEL_RESULT_ROWS_OWNER_ERROR;
        if(row.has_main_xp) row.main_start_xp=xp;
        xp=0;
        if(!ops->hero_total_xp(ops->ctx,player,1,&row.has_secondary_xp,&xp))
            return MARVEL_RESULT_ROWS_OWNER_ERROR;
        if(row.has_secondary_xp) row.secondary_start_xp=xp;
        if(!ops->stage_row(ops->ctx,i,summary.eligible_rows,player,&row))
            return MARVEL_RESULT_ROWS_STAGING_ERROR;
        ++summary.eligible_rows;
    }
    *out=summary;
    return MARVEL_RESULT_ROWS_OK;
}
