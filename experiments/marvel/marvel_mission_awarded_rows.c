#include "marvel_mission_awarded_rows.h"

typedef struct AwardedRows {
    const MarvelMissionAwardedRowOps *ops;
    MarvelMissionResultRoute route;
    MarvelMissionAwardedRowsIssue issue;
} AwardedRows;

static bool actual_count(void *ctx,size_t *out)
{
    AwardedRows *p=ctx;
    const MarvelResultRosterOps *r=p->ops->rows;
    return r->registered_count(r->ctx,out);
}

static bool actual_player(void *ctx,size_t i,const MarvelResultRegisteredPlayer **out)
{
    AwardedRows *p=ctx;
    const MarvelResultRosterOps *r=p->ops->rows;
    p->issue.roster_ordinal=i;
    p->issue.result_ordinal=SIZE_MAX;
    p->issue.award_attempted=false;
    p->issue.append_attempted=false;
    p->issue.award_status=MARVEL_MISSION_AWARD_NOT_SELECTED;
    return r->registered_at(r->ctx,i,out);
}

static bool actual_slot_count(void *ctx,const MarvelResultRegisteredPlayer *player,size_t *out)
{
    const MarvelResultRosterOps *r=((AwardedRows*)ctx)->ops->rows;
    return r->hero_slot_count(r->ctx,player,out);
}

static bool actual_slot_used(void *ctx,const MarvelResultRegisteredPlayer *player,size_t i,bool *out)
{
    const MarvelResultRosterOps *r=((AwardedRows*)ctx)->ops->rows;
    return r->hero_slot_used(r->ctx,player,i,out);
}

static bool actual_fields(void *ctx,const MarvelResultRegisteredPlayer *player,MarvelResultEligibleFields *out)
{
    const MarvelResultRosterOps *r=((AwardedRows*)ctx)->ops->rows;
    return r->eligible_fields(r->ctx,player,out);
}

static bool actual_xp(void *ctx,const MarvelResultRegisteredPlayer *player,size_t i,bool *has,int32_t *out)
{
    const MarvelResultRosterOps *r=((AwardedRows*)ctx)->ops->rows;
    return r->hero_total_xp(r->ctx,player,i,has,out);
}

/* The existing builder visits this only after reading both real XP slots,
 * still before append and before proceeding to the next registered player. */
static bool finish_row(void *ctx,size_t roster,size_t result,const MarvelResultRegisteredPlayer *player,
                       const MarvelResultEligibleRow *partial)
{
    AwardedRows *p=ctx;
    p->issue.result_ordinal=result;
    p->issue.award_attempted=true;
    uint8_t code;
    p->issue.award_status=marvel_select_mission_award(p->route,player,p->ops->awards,&code);
    if(p->issue.award_status!=MARVEL_MISSION_AWARD_OK) return false;
    const MarvelMissionAwardedRow row={.result=*partial,.level_award=code};
    p->issue.append_attempted=true;
    return p->ops->append(p->ops->append_ctx,roster,result,player,&row);
}

MarvelMissionAwardedRowsStatus marvel_stage_awarded_mission_rows(MarvelMissionResultRoute route,
    const MarvelMissionAwardedRowOps *ops,MarvelResultRowSummary *out,MarvelMissionAwardedRowsIssue *issue)
{
    AwardedRows p={.ops=ops,.route=route,.issue={
        .rows_status=MARVEL_RESULT_ROWS_INVALID,.award_status=MARVEL_MISSION_AWARD_NOT_SELECTED,
        .roster_ordinal=SIZE_MAX,.result_ordinal=SIZE_MAX}};
    if(issue) *issue=p.issue;
    if(route==MARVEL_MISSION_RESULT_NOT_SELECTED) {
        if(issue) issue->rows_status=MARVEL_RESULT_ROWS_NOT_SELECTED;
        return MARVEL_AWARDED_ROWS_NOT_SELECTED;
    }
    if(route!=MARVEL_MISSION_RESULT_LOCAL) {
        if(issue) issue->rows_status=MARVEL_RESULT_ROWS_UNSUPPORTED_ROUTE;
        return MARVEL_AWARDED_ROWS_UNSUPPORTED_ROUTE;
    }
    if(!ops||!out||!ops->rows||!ops->awards||!ops->append)
        return MARVEL_AWARDED_ROWS_INVALID_BINDING;
    const MarvelResultRosterOps *r=ops->rows;
    const MarvelMissionAwardOps *a=ops->awards;
    if(r->ctx!=a->ctx||r->registered_count!=a->registered_count||r->registered_at!=a->registered_at||
       !r->registered_count||!r->registered_at||!r->hero_slot_count||!r->hero_slot_used||
       !r->eligible_fields||!r->hero_total_xp||!a->score)
        return MARVEL_AWARDED_ROWS_INVALID_BINDING;

    const MarvelResultRosterOps wrapped={
        .ctx=&p,.registered_count=actual_count,.registered_at=actual_player,
        .hero_slot_count=actual_slot_count,.hero_slot_used=actual_slot_used,
        .eligible_fields=actual_fields,.hero_total_xp=actual_xp,.stage_row=finish_row};
    p.issue.rows_status=marvel_stage_eligible_mission_rows(route,&wrapped,out);
    if(issue) *issue=p.issue;
    if(p.issue.rows_status==MARVEL_RESULT_ROWS_OK) return MARVEL_AWARDED_ROWS_OK;
    if(p.issue.award_attempted&&p.issue.award_status!=MARVEL_MISSION_AWARD_OK)
        return MARVEL_AWARDED_ROWS_AWARD_ERROR;
    if(p.issue.append_attempted) return MARVEL_AWARDED_ROWS_APPEND_ERROR;
    return MARVEL_AWARDED_ROWS_ROSTER_ERROR;
}
