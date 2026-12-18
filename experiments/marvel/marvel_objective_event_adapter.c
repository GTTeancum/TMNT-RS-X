#include "marvel_objective_event_adapter.h"

#include <limits.h>
#include <string.h>

static bool same_guid(MarvelCookedGuid a,MarvelCookedGuid b)
{
    return !memcmp(a.identity,b.identity,sizeof a.identity);
}

static bool typed(const MarvelCookedStageChallenge *q)
{
    return q&&q->kind>=MARVEL_STAGE_CHALLENGE_BREAKABLE_SPAWNER&&
           q->kind<=MARVEL_STAGE_CHALLENGE_PERFORM_HIT;
}

bool marvel_objective_identity_reset(MarvelObjectiveIdentity *t,const Challenge *owner,
    const MarvelCookedStageChallenge *q,MarvelCookedGuid *victims,size_t victim_capacity,
    int32_t *damages,size_t damage_capacity)
{
    if(!t||!owner||!typed(q)||(!victims&&victim_capacity)||(!damages&&damage_capacity))
        return false;
    *t=(MarvelObjectiveIdentity){
        .owner=owner,.objective=q->id,.kind=q->kind,.victims=victims,
        .victim_capacity=victim_capacity,.damages=damages,.damage_capacity=damage_capacity,
        .last_token=-1
    };
    return true;
}

static MarvelObjectiveEventResult read_actor(const MarvelObjectiveAdapterOps *ops,Scene *s,
                                              const SceneObject *actor,MarvelObjectiveActorView *o)
{
    *o=(MarvelObjectiveActorView){0};
    if(!actor) return MARVEL_OBJECTIVE_EVENT_IGNORED;
    if(!ops->actor_view(ops->ctx,s,actor,o)) return MARVEL_OBJECTIVE_EVENT_OWNER_ERROR;
    return MARVEL_OBJECTIVE_EVENT_TRACKED;
}

/* TRACKED is an accepted attribution (not a mutation yet). An unfiltered
 * objective deliberately does not require a Player owner. */
static MarvelObjectiveEventResult attributed(const MarvelObjectiveAdapterOps *ops,Scene *s,
    const MarvelCookedStageChallenge *q,const SceneObject *source,bool tossed,
    MarvelObjectiveActorView *player)
{
    *player=(MarvelObjectiveActorView){0};
    if(!q->character.size) return MARVEL_OBJECTIVE_EVENT_TRACKED;
    if(!q->character.data||!ops->resolve_character_index) return MARVEL_OBJECTIVE_EVENT_INVALID;
    int32_t char_index=0;
    if(!ops->resolve_character_index(ops->ctx,q->character,&char_index))
        return MARVEL_OBJECTIVE_EVENT_OWNER_ERROR;
    MarvelObjectiveEventResult rc=read_actor(ops,s,source,player);
    if(rc!=MARVEL_OBJECTIVE_EVENT_TRACKED) return rc;
    if(player->kind==MARVEL_OBJECTIVE_ACTOR_PROJECTILE)
        rc=read_actor(ops,s,player->projectile_owner,player);
    else if(tossed&&player->kind==MARVEL_OBJECTIVE_ACTOR_ENEMY)
        rc=read_actor(ops,s,player->enemy_last_attacker,player);
    if(rc!=MARVEL_OBJECTIVE_EVENT_TRACKED) return rc;
    return player->kind==MARVEL_OBJECTIVE_ACTOR_PLAYER&&player->local_player&&
           player->has_current_hero&&player->current_hero_index==char_index
           ?MARVEL_OBJECTIVE_EVENT_TRACKED:MARVEL_OBJECTIVE_EVENT_IGNORED;
}

static MarvelObjectiveEventResult target_match(const MarvelCookedStageChallenge *q,MarvelCookedBytes name)
{
    if(!q->target_count) return MARVEL_OBJECTIVE_EVENT_TRACKED;
    if(!name.data) return name.size?MARVEL_OBJECTIVE_EVENT_INVALID:MARVEL_OBJECTIVE_EVENT_IGNORED;
    bool match=false;
    for(size_t i=0;i<q->target_count;++i) {
        MarvelCookedBytes target;
        if(!marvel_cooked_stage_challenge_target_at(q,i,&target)) return MARVEL_OBJECTIVE_EVENT_INVALID;
        if(name.size==target.size&&(!name.size||!memcmp(name.data,target.data,name.size))) match=true;
    }
    return match?MARVEL_OBJECTIVE_EVENT_TRACKED:MARVEL_OBJECTIVE_EVENT_IGNORED;
}

static MarvelObjectiveEventResult attack_match(const MarvelCookedStageChallenge *q,
                                                const MarvelObjectiveEvent *ev)
{
    switch(marvel_objective_match_attack(q,ev->has_attack_stats?&ev->attack_stats_id:NULL)) {
    case MARVEL_OBJECTIVE_ATTACK_MATCH: return MARVEL_OBJECTIVE_EVENT_TRACKED;
    case MARVEL_OBJECTIVE_ATTACK_NO_MATCH: return MARVEL_OBJECTIVE_EVENT_IGNORED;
    case MARVEL_OBJECTIVE_ATTACK_UNSUPPORTED: return MARVEL_OBJECTIVE_EVENT_UNSUPPORTED;
    case MARVEL_OBJECTIVE_ATTACK_MALFORMED: return MARVEL_OBJECTIVE_EVENT_INVALID;
    }
    return MARVEL_OBJECTIVE_EVENT_INVALID;
}

static MarvelObjectiveEventResult remember_victim(MarvelObjectiveIdentity *t,MarvelCookedGuid id,
                                                   bool new_bucket)
{
    const size_t live=new_bucket?0:t->victim_count;
    for(size_t i=0;i<live;++i)
        if(same_guid(t->victims[i],id)) return MARVEL_OBJECTIVE_EVENT_IGNORED;
    if(live>=t->victim_capacity) return MARVEL_OBJECTIVE_EVENT_NO_CAPACITY;
    t->victims[live]=id;
    t->victim_count=live+1;
    return MARVEL_OBJECTIVE_EVENT_TRACKED;
}

static MarvelObjectiveEventResult update(const MarvelObjectiveAdapterOps *ops,Scene *s,Challenge *owner,
                                         const MarvelCookedStageChallenge *q,int32_t remaining)
{
    return ops->set_remaining(ops->ctx,s,owner,q,remaining)?
        MARVEL_OBJECTIVE_EVENT_UPDATED:MARVEL_OBJECTIVE_EVENT_OWNER_ERROR;
}

static MarvelObjectiveEventResult decrement(const MarvelObjectiveAdapterOps *ops,Scene *s,Challenge *owner,
                                            const MarvelCookedStageChallenge *q)
{
    if(owner->remaining==INT32_MIN) return MARVEL_OBJECTIVE_EVENT_INVALID;
    return update(ops,s,owner,q,owner->remaining-1);
}

static MarvelObjectiveEventResult damage(Scene *s,Challenge *owner,const MarvelCookedStageChallenge *q,
    MarvelObjectiveIdentity *t,const MarvelObjectiveAdapterOps *ops,const MarvelObjectiveEvent *ev)
{
    if(ev->kind!=MARVEL_OBJECTIVE_DAMAGE_RESULT||!ev->did_damage) return MARVEL_OBJECTIVE_EVENT_IGNORED;
    MarvelObjectiveEventResult rc=attack_match(q,ev);
    if(rc!=MARVEL_OBJECTIVE_EVENT_TRACKED) return rc;
    MarvelObjectiveActorView victim,player;
    rc=read_actor(ops,s,ev->victim,&victim);
    if(rc!=MARVEL_OBJECTIVE_EVENT_TRACKED) return rc;
    if(q->kind==MARVEL_STAGE_CHALLENGE_AVOID_ATTACK) {
        if(victim.kind!=MARVEL_OBJECTIVE_ACTOR_PLAYER||!victim.local_player)
            return MARVEL_OBJECTIVE_EVENT_IGNORED;
        if(!ev->has_damage_instance||owner->remaining==INT32_MIN)
            return MARVEL_OBJECTIVE_EVENT_INVALID;
        for(size_t i=0;i<t->damage_count;++i)
            if(t->damages[i]==ev->damage_instance) return MARVEL_OBJECTIVE_EVENT_IGNORED;
        if(t->damage_count>=t->damage_capacity) return MARVEL_OBJECTIVE_EVENT_NO_CAPACITY;
        t->damages[t->damage_count++]=ev->damage_instance;
        return decrement(ops,s,owner,q);
    }
    if(victim.kind!=MARVEL_OBJECTIVE_ACTOR_ENEMY) return MARVEL_OBJECTIVE_EVENT_IGNORED;
    rc=attributed(ops,s,q,ev->attacker_or_thrower,false,&player);
    if(rc!=MARVEL_OBJECTIVE_EVENT_TRACKED) return rc;
    if(q->kind==MARVEL_STAGE_CHALLENGE_PERFORM_HIT) {
        if(!ev->has_damage_instance) return MARVEL_OBJECTIVE_EVENT_INVALID;
        if(ev->damage_instance==t->last_token||ev->damage_instance==INT32_MIN+1)
            return MARVEL_OBJECTIVE_EVENT_IGNORED;
        if(owner->remaining==INT32_MIN) return MARVEL_OBJECTIVE_EVENT_INVALID;
        t->last_token=ev->damage_instance;
        return decrement(ops,s,owner,q);
    }
    if(!victim.has_id) return MARVEL_OBJECTIVE_EVENT_INVALID;
    int32_t token=0;
    if(q->kind==MARVEL_STAGE_CHALLENGE_SPECIAL_ATTACK) {
        /* Native takes its player from the explicit hero attribution path.
         * Without it there is no verified source instance to observe. */
        if(!q->character.size) return MARVEL_OBJECTIVE_EVENT_UNSUPPORTED;
        if(!player.has_special_instance) return MARVEL_OBJECTIVE_EVENT_INVALID;
        token=player.special_instance;
    } else {
        if(!ev->has_damage_instance) return MARVEL_OBJECTIVE_EVENT_INVALID;
        token=ev->damage_instance;
    }
    const bool changed=token!=t->last_token;
    rc=remember_victim(t,victim.actor_id,changed);
    if(rc!=MARVEL_OBJECTIVE_EVENT_TRACKED&&rc!=MARVEL_OBJECTIVE_EVENT_IGNORED) return rc;
    if(changed) t->last_token=token;
    if(q->count<=0||t->victim_count>=(size_t)q->count)
        return update(ops,s,owner,q,0);
    return rc;
}

static MarvelObjectiveEventResult victim_event(Scene *s,Challenge *owner,const MarvelCookedStageChallenge *q,
    MarvelObjectiveIdentity *t,const MarvelObjectiveAdapterOps *ops,const MarvelObjectiveEvent *ev,
    MarvelObjectiveEventKind expected)
{
    if(ev->kind!=expected) return MARVEL_OBJECTIVE_EVENT_IGNORED;
    MarvelObjectiveActorView victim,player;
    MarvelObjectiveEventResult rc=read_actor(ops,s,ev->victim,&victim);
    if(rc!=MARVEL_OBJECTIVE_EVENT_TRACKED) return rc;
    const bool broken=expected==MARVEL_OBJECTIVE_BREAKABLE_DEATH;
    const bool tossed=expected==MARVEL_OBJECTIVE_TOSSED_ENEMY_IN_PIT;
    if(victim.kind!=(broken?MARVEL_OBJECTIVE_ACTOR_BREAKABLE:MARVEL_OBJECTIVE_ACTOR_ENEMY)||
       (tossed&&!ev->attacker_or_thrower)) return MARVEL_OBJECTIVE_EVENT_IGNORED;
    if(!broken) {
        if(!tossed) {
            rc=attack_match(q,ev);
            if(rc!=MARVEL_OBJECTIVE_EVENT_TRACKED) return rc;
        }
        rc=attributed(ops,s,q,ev->attacker_or_thrower,tossed,&player);
        if(rc!=MARVEL_OBJECTIVE_EVENT_TRACKED) return rc;
    }
    if(!tossed) {
        rc=target_match(q,victim.exact_object_name);
        if(rc!=MARVEL_OBJECTIVE_EVENT_TRACKED) return rc;
    }
    if(!victim.has_id||owner->remaining==INT32_MIN) return MARVEL_OBJECTIVE_EVENT_INVALID;
    rc=remember_victim(t,victim.actor_id,false);
    return rc==MARVEL_OBJECTIVE_EVENT_TRACKED?decrement(ops,s,owner,q):rc;
}

MarvelObjectiveEventResult marvel_objective_dispatch_identity(Scene *s,Challenge *owner,
    const MarvelCookedStageChallenge *q,MarvelObjectiveIdentity *t,
    const MarvelObjectiveAdapterOps *ops,const MarvelObjectiveEvent *ev)
{
    if(!s||!owner||!owner->data||!typed(q)||!t||!ops||!ops->actor_view||!ops->set_remaining||!ev||
       t->owner!=owner||t->kind!=q->kind||!same_guid(t->objective,q->id)||
       t->victim_count>t->victim_capacity||t->damage_count>t->damage_capacity||
       (!t->victims&&t->victim_capacity)||(!t->damages&&t->damage_capacity))
        return MARVEL_OBJECTIVE_EVENT_INVALID;
    if(!s->story||owner->completed||owner->failed) return MARVEL_OBJECTIVE_EVENT_IGNORED;
    switch(q->kind) {
    case MARVEL_STAGE_CHALLENGE_AVOID_ATTACK:
    case MARVEL_STAGE_CHALLENGE_MULTI_HIT:
    case MARVEL_STAGE_CHALLENGE_SPECIAL_ATTACK:
    case MARVEL_STAGE_CHALLENGE_PERFORM_HIT:
        return damage(s,owner,q,t,ops,ev);
    case MARVEL_STAGE_CHALLENGE_DEFEAT_ENEMIES:
        return victim_event(s,owner,q,t,ops,ev,MARVEL_OBJECTIVE_ENEMY_DEFEATED);
    case MARVEL_STAGE_CHALLENGE_TOSSED_IN_PIT:
        return victim_event(s,owner,q,t,ops,ev,MARVEL_OBJECTIVE_TOSSED_ENEMY_IN_PIT);
    case MARVEL_STAGE_CHALLENGE_BREAKABLE_DEATH:
        return victim_event(s,owner,q,t,ops,ev,MARVEL_OBJECTIVE_BREAKABLE_DEATH);
    case MARVEL_STAGE_CHALLENGE_BREAKABLE_SPAWNER:
    case MARVEL_STAGE_CHALLENGE_DRONE_DETECT:
    case MARVEL_STAGE_CHALLENGE_PATH_SELECTION:
        return MARVEL_OBJECTIVE_EVENT_UNSUPPORTED;
    }
    return MARVEL_OBJECTIVE_EVENT_INVALID;
}
