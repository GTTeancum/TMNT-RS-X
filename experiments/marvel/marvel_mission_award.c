#include "marvel_mission_award.h"

enum { AWARD_TOP_SCORE=0, AWARD_MOST_KOS=1, AWARD_DODGES_JUMPS=2, AWARD_SPRINT=3,
       AWARD_DODGES_BLOCKS=4, AWARD_PARRIES=5, AWARD_DAMAGE_TAKEN=6, AWARD_PICKUPS=7,
       AWARD_FEWEST_KOS=8, AWARD_SWAPS=9, AWARD_POWER_ATTACKS=10, AWARD_NONE=11 };

/* C signed addition would be undefined on overflow; the source IL uses
 * unchecked signed 32-bit add followed by a signed comparison. */
static int32_t add_source(int32_t a,int32_t b)
{
    int64_t v=(int64_t)a+b;
    if(v>INT32_MAX) v-=INT64_C(4294967296);
    if(v<INT32_MIN) v+=INT64_C(4294967296);
    return (int32_t)v;
}

static bool metric(const MarvelMissionAwardOps *ops,const MarvelResultRegisteredPlayer *p,
                   uint8_t code,int32_t *out)
{
    MarvelMissionAwardStat stat;
    switch(code) {
    case AWARD_MOST_KOS: case AWARD_FEWEST_KOS: stat=MARVEL_AWARD_ENEMIES_DEFEATED; break;
    case AWARD_DODGES_JUMPS: case AWARD_DODGES_BLOCKS: stat=MARVEL_AWARD_DODGES; break;
    case AWARD_PARRIES: stat=MARVEL_AWARD_PARRIES; break;
    case AWARD_DAMAGE_TAKEN: stat=MARVEL_AWARD_DAMAGE_TAKEN; break;
    case AWARD_PICKUPS: stat=MARVEL_AWARD_PICKUPS; break;
    case AWARD_SWAPS: stat=MARVEL_AWARD_SWAPS; break;
    case AWARD_POWER_ATTACKS: stat=MARVEL_AWARD_POWER_ATTACKS; break;
    default:return false;
    }
    int32_t first=0;
    if(!ops->stat(ops->ctx,p,stat,&first)) return false;
    if(code==AWARD_DODGES_JUMPS||code==AWARD_DODGES_BLOCKS) {
        int32_t second=0;
        const MarvelMissionAwardStat other=code==AWARD_DODGES_JUMPS?MARVEL_AWARD_JUMPS:MARVEL_AWARD_BLOCKS;
        if(!ops->stat(ops->ctx,p,other,&second)) return false;
        first=add_source(first,second);
    }
    *out=first;
    return true;
}

/* Returns 1 for accepted, 0 for rejected, -1 for an unavailable observation. */
static int compare(const MarvelMissionAwardOps *ops,size_t count,
                   const MarvelResultRegisteredPlayer *subject,uint8_t code)
{
    if(code==AWARD_TOP_SCORE) return 0; /* CompareTo(0) short-circuits before any registry read. */
    for(size_t i=0;i<count;++i) {
        const MarvelResultRegisteredPlayer *peer=NULL;
        if(!ops->registered_at(ops->ctx,i,&peer)) return -1;
        if(!peer) continue;
        uint8_t peer_id=0,subject_id=0;
        if(!ops->player_id(ops->ctx,peer,&peer_id)||!ops->player_id(ops->ctx,subject,&subject_id))
            return -1;
        if(peer_id==subject_id) continue;
        if(code==AWARD_SPRINT) {
            float a=0.f,b=0.f;
            if(!ops->time_sprinting||!ops->time_sprinting(ops->ctx,subject,&a)||
               !ops->time_sprinting(ops->ctx,peer,&b)) return -1;
            if(a<b) return 0; /* source bge.un: an unordered comparison does not reject. */
        } else {
            int32_t a=0,b=0;
            if(!ops->stat||!metric(ops,subject,code,&a)||!metric(ops,peer,code,&b)) return -1;
            if(code==AWARD_FEWEST_KOS?a>b:a<b) return 0;
        }
    }
    return 1;
}

MarvelMissionAwardStatus marvel_select_mission_award(MarvelMissionResultRoute route,
    const MarvelResultRegisteredPlayer *subject,const MarvelMissionAwardOps *ops,uint8_t *out)
{
    if(route==MARVEL_MISSION_RESULT_NOT_SELECTED) return MARVEL_MISSION_AWARD_NOT_SELECTED;
    if(route!=MARVEL_MISSION_RESULT_LOCAL) return MARVEL_MISSION_AWARD_UNSUPPORTED_ROUTE;
    if(!subject||!ops||!out) return MARVEL_MISSION_AWARD_INVALID;
    if(!ops->registered_count||!ops->registered_at||!ops->score)
        return MARVEL_MISSION_AWARD_PROVIDER_UNAVAILABLE;
    size_t count=0;
    int32_t top=0;
    bool registered=false;
    if(!ops->registered_count(ops->ctx,&count)) return MARVEL_MISSION_AWARD_PROVIDER_UNAVAILABLE;
    for(size_t i=0;i<count;++i) {
        const MarvelResultRegisteredPlayer *p=NULL;
        int32_t score=0;
        if(!ops->registered_at(ops->ctx,i,&p)) return MARVEL_MISSION_AWARD_PROVIDER_UNAVAILABLE;
        if(!p) continue;
        if(p==subject) registered=true;
        if(!ops->score(ops->ctx,p,&score)) return MARVEL_MISSION_AWARD_PROVIDER_UNAVAILABLE;
        if(score>=top&&!ops->score(ops->ctx,p,&top)) return MARVEL_MISSION_AWARD_PROVIDER_UNAVAILABLE;
    }
    if(!registered) return MARVEL_MISSION_AWARD_INVALID;
    int32_t subject_score=0;
    if(!ops->score(ops->ctx,subject,&subject_score)) return MARVEL_MISSION_AWARD_PROVIDER_UNAVAILABLE;
    if(subject_score==top) {
        *out=AWARD_TOP_SCORE;
        return MARVEL_MISSION_AWARD_OK;
    }
    bool has_different_id_peer=false;
    if(!ops->player_id||!ops->comparison_bindings_ready||!ops->draw_inclusive||
       !ops->comparison_bindings_ready(ops->ctx,subject,&has_different_id_peer)||
       (has_different_id_peer&&(!ops->stat||!ops->time_sprinting)))
        return MARVEL_MISSION_AWARD_PROVIDER_UNAVAILABLE;
    int32_t raw=0;
    if(!ops->draw_inclusive(ops->ctx,0,11,&raw)||raw<0||raw>11)
        return MARVEL_MISSION_AWARD_RNG_ERROR;
    uint8_t candidate=(uint8_t)raw;
    for(unsigned attempt=0;attempt<11;++attempt) {
        ++candidate;
        if(candidate>=AWARD_NONE) candidate=AWARD_TOP_SCORE;
        const int accepted=compare(ops,count,subject,candidate);
        if(accepted<0) return MARVEL_MISSION_AWARD_PROVIDER_UNAVAILABLE;
        if(accepted) {
            *out=candidate;
            return MARVEL_MISSION_AWARD_OK;
        }
    }
    *out=AWARD_NONE;
    return MARVEL_MISSION_AWARD_OK;
}
