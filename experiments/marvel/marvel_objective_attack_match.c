#include "marvel_objective_attack_match.h"

#include <string.h>

MarvelObjectiveAttackMatch marvel_objective_match_attack(const MarvelCookedStageChallenge *c,
                                                          const MarvelCookedGuid *attack_stats_id)
{
    if(!c) return MARVEL_OBJECTIVE_ATTACK_MALFORMED;
    bool empty_matches=false;
    switch(c->kind) {
    case MARVEL_STAGE_CHALLENGE_AVOID_ATTACK:
    case MARVEL_STAGE_CHALLENGE_DEFEAT_ENEMIES:
        empty_matches=true;
        break;
    case MARVEL_STAGE_CHALLENGE_MULTI_HIT:
    case MARVEL_STAGE_CHALLENGE_SPECIAL_ATTACK:
    case MARVEL_STAGE_CHALLENGE_PERFORM_HIT:
        break;
    default:
        return MARVEL_OBJECTIVE_ATTACK_UNSUPPORTED;
    }
    if(!attack_stats_id) return MARVEL_OBJECTIVE_ATTACK_NO_MATCH;
    bool matched=empty_matches&&c->attack_count==0;
    for(size_t i=0;i<c->attack_count;++i) {
        MarvelCookedStageAttackRef row;
        if(!marvel_cooked_stage_challenge_attack_at(c,i,&row))
            return MARVEL_OBJECTIVE_ATTACK_MALFORMED;
        if(!memcmp(row.id.identity,attack_stats_id->identity,sizeof row.id.identity))
            matched=true;
    }
    return matched?MARVEL_OBJECTIVE_ATTACK_MATCH:MARVEL_OBJECTIVE_ATTACK_NO_MATCH;
}
