#include "marvel_objective_stage_bind.h"

static bool nonempty_id(MarvelExtId id)
{
    static const MarvelExtId empty={{0}};
    return !marvel_ext_id_equal(id,empty);
}

static bool compatible(const Challenge *native,const MarvelExtObjective *q)
{
    if(!native||!native->data||!q||!nonempty_id(q->id)) return false;
    /* TMNT packer and world-map loader store GUID in textual byte order. */
    return !memcmp(native->data->id,q->id.bytes,sizeof q->id.bytes)&&native->data->count==q->count;
}

static bool supported_receiver(uint32_t kind)
{
    switch(kind) {
    case MARVEL_EXT_OBJECTIVE_BREAKABLE_SPAWNER:
    case MARVEL_EXT_OBJECTIVE_DRONE_DETECT:
    case MARVEL_EXT_OBJECTIVE_AVOID_ATTACK:
    case MARVEL_EXT_OBJECTIVE_BREAKABLE_DEATH:
    case MARVEL_EXT_OBJECTIVE_MULTI_HIT:
    case MARVEL_EXT_OBJECTIVE_DEFEAT_ENEMIES:
    case MARVEL_EXT_OBJECTIVE_SPECIAL_ATTACK:
    case MARVEL_EXT_OBJECTIVE_TOSSED_IN_PIT:
    case MARVEL_EXT_OBJECTIVE_PERFORM_HIT:
        return true; /* recipient kind only; does not certify a live producer */
    default:return false;
    }
}

MarvelObjectiveStageBindStatus marvel_bind_objective_stage(bool selected_marvel_story,
    MarvelExtBytes selected_key,int32_t selected_index,const Challenges *native,
    const MarvelExtObjectiveStage *stage,const MarvelExtObjective *objectives,size_t count,
    const MarvelExtObjectiveResources *resources,MarvelObjectiveStageBinding *out)
{
    if(!out) return MARVEL_OBJECTIVE_STAGE_INVALID;
    *out=(MarvelObjectiveStageBinding){0}; /* avoid a stale prior-stage bind after failure */
    if(!selected_marvel_story) return MARVEL_OBJECTIVE_STAGE_NOT_SELECTED;
    if(!native||!stage||!resources||!selected_key.data||!selected_key.size||
       native->count<0||!marvel_ext_objective_range(stage->objectives,count)||
       (!objectives&&count))
        return MARVEL_OBJECTIVE_STAGE_INVALID;
    MarvelExtBytes authored_key;
    if(!marvel_ext_text_at(resources->text,stage->stage_key,&authored_key)||!authored_key.size)
        return MARVEL_OBJECTIVE_STAGE_INVALID;
    if(stage->source_stage_index!=selected_index||authored_key.size!=selected_key.size||
       memcmp(authored_key.data,selected_key.data,selected_key.size))
        return MARVEL_OBJECTIVE_STAGE_WRONG_STAGE;
    if(stage->objectives.count>CHALLENGE_MAX||native->count>CHALLENGE_MAX)
        return MARVEL_OBJECTIVE_STAGE_CAPACITY;
    if(stage->objectives.count!=(size_t)native->count)
        return MARVEL_OBJECTIVE_STAGE_SLOT_MISMATCH;
    MarvelObjectiveStageBinding v={.owner=native,.stage=stage,.resources=resources,
        .count=stage->objectives.count};
    for(size_t i=0;i<v.count;++i) {
        const MarvelExtObjective *q=&objectives[(size_t)stage->objectives.first+i];
        if(!supported_receiver(q->kind)) return MARVEL_OBJECTIVE_STAGE_UNSUPPORTED_KIND;
        if(!compatible(&native->items[i],q)) return MARVEL_OBJECTIVE_STAGE_SLOT_MISMATCH;
        for(size_t j=0;j<i;++j)
            if(marvel_ext_id_equal(v.by_slot[j]->id,q->id)) return MARVEL_OBJECTIVE_STAGE_SLOT_MISMATCH;
        v.by_slot[i]=q;
    }
    *out=v;
    return MARVEL_OBJECTIVE_STAGE_BOUND;
}

const MarvelExtObjective *marvel_objective_stage_slot(const MarvelObjectiveStageBinding *b,
    const MarvelExtObjectiveStage *current_stage,const Challenges *native,size_t slot,
    const Challenge *c)
{
    if(!b||!native||native!=b->owner||!current_stage||current_stage!=b->stage||
       native->count<0||(size_t)native->count!=b->count||slot>=b->count||slot>=CHALLENGE_MAX||
       c!=&native->items[slot]||!compatible(c,b->by_slot[slot])) return NULL;
    return b->by_slot[slot];
}
