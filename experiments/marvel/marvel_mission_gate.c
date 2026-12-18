#include "marvel_mission_gate.h"
#include <string.h>

static bool single(const MarvelMissionGateOps *o,const char *id,bool *out)
{
    int32_t count;
    if(!id||!o->completion_count(o->ctx,id,&count)) return false;
    *out=count>0;
    return true;
}

bool marvel_mission_completion(const MarvelMissionGateOps *o,const char *id,bool *out)
{
    if(!o||!id||!out||!o->completion_count) return false;
    if(strcmp(id,"All")) return single(o,id,out);
    if(!o->stage_count||!o->stage_at||!o->stage) return false;
    for(size_t n=0;n<o->stage_count(o->ctx);++n){
        uint64_t actor;
        MarvelMissionView row;
        if(!o->stage_at(o->ctx,n,&actor)||!actor||!o->stage(o->ctx,actor,&row)) return false;
        if(row.debug_only) continue;
        /* Recursive 'All' from an invalid authored stage named All is not
         * normal retail data. Report unsupported instead of looping. */
        if(!row.name||!strcmp(row.name,"All")||!single(o,row.name,out)) return false;
        if(!*out) return true;
    }
    *out=true;
    return true;
}

static bool visit(const MarvelMissionGateOps *o,uint64_t id,uint64_t *stack,size_t cap,size_t depth,
                  bool *out)
{
    if(depth==cap) return false;
    for(size_t i=0;i<depth;++i) if(stack[i]==id) return false;
    stack[depth]=id;
    MarvelMissionView row;
    if(!o->stage(o->ctx,id,&row)) return false;
    for(size_t i=0;i<row.prerequisite_count;++i){
        uint64_t dependency;
        if(!o->resolve_prerequisite(o->ctx,id,i,&dependency)) return false;
        if(!dependency) continue;
        if(!visit(o,dependency,stack,cap,depth+1,out)) return false;
        if(!*out) return true;
        MarvelMissionView prior;
        if(!o->stage(o->ctx,dependency,&prior)||
           !marvel_mission_completion(o,prior.id,out)) return false;
        if(!*out) return true;
    }
    *out=true;
    return true;
}

bool marvel_mission_gate(const MarvelMissionGateOps *o,uint64_t id,bool cheat,
                          uint64_t *scratch,size_t cap,bool *out)
{
    if(!out) return false;
    if(cheat){*out=true;return true;}
    return o&&id&&o->stage&&o->resolve_prerequisite&&scratch&&cap&&visit(o,id,scratch,cap,0,out);
}
