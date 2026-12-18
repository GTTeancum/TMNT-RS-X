#include "marvel_objective_attack_match.h"

MarvelObjectiveAttackMatch marvel_objective_match_attack(const MarvelExtObjective *c,
    const MarvelExtObjectiveResources *r,const MarvelExtId *attack_stats_id)
{
    if(!c||!r) return MARVEL_OBJECTIVE_ATTACK_MALFORMED;
    bool empty_matches=false;
    switch(c->kind) {
    case MARVEL_EXT_OBJECTIVE_AVOID_ATTACK:
    case MARVEL_EXT_OBJECTIVE_DEFEAT_ENEMIES:
        empty_matches=true;
        break;
    case MARVEL_EXT_OBJECTIVE_MULTI_HIT:
    case MARVEL_EXT_OBJECTIVE_SPECIAL_ATTACK:
    case MARVEL_EXT_OBJECTIVE_PERFORM_HIT:
        break;
    default:
        return MARVEL_OBJECTIVE_ATTACK_UNSUPPORTED;
    }
    if(!attack_stats_id) return MARVEL_OBJECTIVE_ATTACK_NO_MATCH;
    if(!marvel_ext_objective_range(c->attacks,r->attack_count))
        return MARVEL_OBJECTIVE_ATTACK_MALFORMED;
    bool matched=empty_matches&&c->attacks.count==0;
    for(size_t i=0;i<c->attacks.count;++i) {
        MarvelExtId required;
        if(!marvel_ext_objective_attack_at(r,c->attacks,i,&required))
            return MARVEL_OBJECTIVE_ATTACK_MALFORMED;
        if(marvel_ext_id_equal(required,*attack_stats_id))
            matched=true;
    }
    return matched?MARVEL_OBJECTIVE_ATTACK_MATCH:MARVEL_OBJECTIVE_ATTACK_NO_MATCH;
}
