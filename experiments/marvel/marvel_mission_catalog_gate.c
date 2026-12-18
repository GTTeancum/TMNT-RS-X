#include "marvel_mission_catalog_gate.h"
#include <string.h>

static const MarvelMissionCatalogRow *row(const MarvelMissionGateCatalog *c,uint64_t id)
{
    for(size_t i=0;i<c->count;++i) if(c->rows[i].handle==id) return c->rows+i;
    return NULL;
}

static size_t count(void *p)
{return ((const MarvelMissionGateCatalog *)p)->count;}

static bool at(void *p,size_t i,uint64_t *out)
{
    const MarvelMissionGateCatalog *c=p;
    if(!out||i>=c->count) return false;
    *out=c->rows[i].handle;
    return true;
}

static size_t count_tokens(const char *s)
{
    if(!s||!*s) return 0;
    size_t n=1;
    for(;*s;++s) if(*s==',') ++n;
    return n;
}

static bool describe(void *p,uint64_t id,MarvelMissionView *out)
{
    const MarvelMissionCatalogRow *s=out?row(p,id):NULL;
    if(!s) return false;
    /* StageData.ID returns StageData.Name in the source. */
    *out=(MarvelMissionView){.name=s->name,.id=s->name,.debug_only=false,
        .prerequisite_count=count_tokens(s->raw_prerequisites)};
    return true;
}

static bool resolve(void *p,uint64_t id,size_t which,uint64_t *out)
{
    const MarvelMissionGateCatalog *c=p;
    const MarvelMissionCatalogRow *s=out?row(c,id):NULL;
    if(!s||!s->raw_prerequisites||!*s->raw_prerequisites) return false;
    const char *token=s->raw_prerequisites;
    while(which--){
        token=strchr(token,',');
        if(!token) return false;
        ++token;
    }
    const char *end=strchr(token,',');
    const size_t size=end?(size_t)(end-token):strlen(token);
    *out=0;
    if(!size) return true; /* empty StageID bypasses both catalog lookups */
    int32_t index=-1;
    for(size_t i=0;i<c->count;++i)
        if(strlen(c->rows[i].name)==size&&!memcmp(c->rows[i].name,token,size)){
            index=c->rows[i].authored_index;
            break;
        }
    /* GetStageIndexByName returns an authored value, not an array offset.
     * StageID then separately finds the first stage with that Index. */
    for(size_t i=0;i<c->count;++i) if(c->rows[i].authored_index==index){
        *out=c->rows[i].handle;
        break;
    }
    return true;
}

static bool completion(void *p,const char *id,int32_t *out)
{
    const MarvelMissionGateCatalog *c=p;
    return c->completion_count(c->save,id,out);
}

bool marvel_mission_gate_bind_catalog(MarvelMissionGateCatalog *c,MarvelMissionGateOps *out)
{
    if(!c||!out||(c->count&&!c->rows)||!c->completion_count) return false;
    for(size_t i=0;i<c->count;++i){
        if(!c->rows[i].handle||!c->rows[i].name) return false;
        for(size_t j=0;j<i;++j) if(c->rows[j].handle==c->rows[i].handle) return false;
    }
    *out=(MarvelMissionGateOps){.ctx=c,.stage_count=count,.stage_at=at,.stage=describe,
        .resolve_prerequisite=resolve,.completion_count=completion};
    return true;
}
