#include "marvel_objective_trigger_adapter.h"

#include <limits.h>
#include <string.h>

static MarvelObjectiveEventResult same_section(const MarvelObjectiveTriggerOps *o,Scene *s,
                                               MarvelExtBytes section)
{
    if(!section.size) return MARVEL_OBJECTIVE_EVENT_TRACKED;
    if(!section.data||!o->active_room_path) return MARVEL_OBJECTIVE_EVENT_INVALID;
    MarvelExtBytes current={0};
    bool stage_room=false;
    if(!o->active_room_path(o->ctx,s,&stage_room,&current)) return MARVEL_OBJECTIVE_EVENT_OWNER_ERROR;
    if(!stage_room) return MARVEL_OBJECTIVE_EVENT_IGNORED;
    if(!current.data) return current.size?MARVEL_OBJECTIVE_EVENT_INVALID:MARVEL_OBJECTIVE_EVENT_IGNORED;
    return current.size==section.size&&!memcmp(current.data,section.data,section.size)
        ?MARVEL_OBJECTIVE_EVENT_TRACKED:MARVEL_OBJECTIVE_EVENT_IGNORED;
}

static MarvelObjectiveEventResult complete(const MarvelObjectiveTriggerOps *o,Scene *s,Challenge *c,
                                           const MarvelExtObjective *q)
{
    return o->complete(o->ctx,s,c,q)?MARVEL_OBJECTIVE_EVENT_UPDATED:MARVEL_OBJECTIVE_EVENT_OWNER_ERROR;
}

static MarvelObjectiveEventResult decrement(const MarvelObjectiveTriggerOps *o,Scene *s,Challenge *c,
                                            const MarvelExtObjective *q)
{
    if(c->remaining==INT32_MIN) return MARVEL_OBJECTIVE_EVENT_INVALID;
    return o->set_remaining(o->ctx,s,c,q,c->remaining-1)
        ?MARVEL_OBJECTIVE_EVENT_UPDATED:MARVEL_OBJECTIVE_EVENT_OWNER_ERROR;
}

MarvelObjectiveEventResult marvel_objective_dispatch_trigger(Scene *s,Challenge *c,
    const MarvelExtObjective *q,const MarvelObjectiveTriggerOps *o,
    const MarvelObjectiveTriggerEvent *ev)
{
    if(!s||!c||!c->data||!q||!o||!o->set_remaining||!o->complete||!ev)
        return MARVEL_OBJECTIVE_EVENT_INVALID;
    const bool avoid_attack=q->kind==MARVEL_EXT_OBJECTIVE_AVOID_ATTACK;
    if(q->kind!=MARVEL_EXT_OBJECTIVE_BREAKABLE_SPAWNER&&q->kind!=MARVEL_EXT_OBJECTIVE_DRONE_DETECT&&
       !(avoid_attack&&ev->kind==MARVEL_OBJECTIVE_REAL_LEVEL_RESULT))
        return MARVEL_OBJECTIVE_EVENT_UNSUPPORTED;
    if(!s->story||c->completed||c->failed) return MARVEL_OBJECTIVE_EVENT_IGNORED;
    /* All three fail-on-zero kinds inherit ChallengeInfo's mission-clear completion. No synthesized
     * completion from wave release, room exit, or an absent result flag. */
    if(ev->kind==MARVEL_OBJECTIVE_REAL_LEVEL_RESULT) {
        if(!ev->has_mission_clear) return MARVEL_OBJECTIVE_EVENT_INVALID;
        return ev->mission_clear?complete(o,s,c,q):MARVEL_OBJECTIVE_EVENT_IGNORED;
    }
    if(q->kind==MARVEL_EXT_OBJECTIVE_BREAKABLE_SPAWNER)
        return ev->kind==MARVEL_OBJECTIVE_BREAKABLE_SPAWNER_RELEASE?
            decrement(o,s,c,q):MARVEL_OBJECTIVE_EVENT_IGNORED;
    if(ev->kind!=MARVEL_OBJECTIVE_DRONE_ALERT&&ev->kind!=MARVEL_OBJECTIVE_ROOM_EXIT_ISSUED)
        return MARVEL_OBJECTIVE_EVENT_IGNORED;
    /* Only these two Drone branches consume the authored section. All other
     * events must stay independent of the section lookup and live room. */
    MarvelExtBytes authored={0};
    if(!q->specific_section.length) {
        if(q->specific_section.offset) return MARVEL_OBJECTIVE_EVENT_INVALID;
    } else if(!o->resources||!marvel_ext_text_at(o->resources->text,q->specific_section,&authored)) {
        return MARVEL_OBJECTIVE_EVENT_INVALID;
    }
    if(ev->kind==MARVEL_OBJECTIVE_ROOM_EXIT_ISSUED&&!authored.size)
        return MARVEL_OBJECTIVE_EVENT_IGNORED;
    const MarvelObjectiveEventResult section=same_section(o,s,authored);
    if(section!=MARVEL_OBJECTIVE_EVENT_TRACKED) return section;
    return ev->kind==MARVEL_OBJECTIVE_DRONE_ALERT?decrement(o,s,c,q):complete(o,s,c,q);
}
