#include "cooked_stage01_catalog.h"
#include <string.h>

static bool guid_equal(MarvelCookedGuid a,MarvelCookedGuid b)
{
    return memcmp(a.identity,b.identity,sizeof a.identity)==0;
}
const MarvelStage01TypedActor *marvel_stage01_typed_actor(const MarvelStage01TypedCatalog *c,MarvelCookedGuid id)
{
    if (!c||!c->objects||c->object_count>c->object_capacity) return NULL;
    for (size_t i=0;i<c->object_count;++i)
        if (guid_equal(c->objects[i].common.id,id)) return c->objects+i;
    return NULL;
}

static bool begin(void *x,size_t i,const MarvelCookedObjectPrefix *a,MarvelCookedStageType t,
                  bool is_texture,void **stage)
{
    MarvelStage01TypedCatalog *c=x;
    if (c->staged||i!=c->object_count||c->object_count>=c->object_capacity||
        marvel_stage01_typed_actor(c,a->id))
        return false;
    c->stage=(MarvelStage01TypedActor){.common=*a,.type=t,.first_field=c->field_count,.is_texture=is_texture};
    c->staged=true;
    *stage=&c->stage;
    return true;
}
static bool role(void *x,void *candidate,const MarvelCookedRoleField *a)
{
    MarvelStage01TypedCatalog *c=x;
    if (!c->staged||candidate!=&c->stage||c->stage.is_texture||c->field_count>=c->field_capacity)
        return false;
    c->fields[c->field_count++]=*a;
    ++c->stage.field_count;
    return true;
}
static bool texture(void *x,void *candidate,const MarvelCookedTextureActor *a)
{
    MarvelStage01TypedCatalog *c=x;
    if (!c->staged||candidate!=&c->stage||!c->stage.is_texture) return false;
    c->stage.texture=*a;
    return true;
}
static bool commit(void *x,void *candidate)
{
    MarvelStage01TypedCatalog *c=x;
    if (!c->staged||candidate!=&c->stage||c->object_count>=c->object_capacity) return false;
    c->objects[c->object_count++]=c->stage;
    c->staged=false;
    return true;
}
static void discard(void *x,void *candidate)
{
    MarvelStage01TypedCatalog *c=x;
    if (c->staged&&candidate==&c->stage) {
        c->field_count=c->stage.first_field;
        c->staged=false;
    }
}
static bool row(void *x,size_t i,const MarvelCookedObjectPrefix *a,MarvelCookedReader *r)
{
    MarvelStage01ObjectSink sink={
        .world=x,.begin=begin,.role_field=role,.texture_actor=texture,.finish=commit,.discard=discard
    };
    return marvel_stage01_read_scene_role(&sink,i,a,r);
}
static bool member(void *x,size_t g,MarvelCookedGuid id)
{
    MarvelStage01TypedCatalog *c=x;
    if (g!=c->group_count||c->member_count>=c->member_capacity) return false;
    const size_t start=c->member_count-c->new_group_members;
    for (size_t i=start;i<c->member_count;++i)
        if (guid_equal(c->members[i],id)) return false; /* stock dictionary Add duplicate */
    c->members[c->member_count++]=id;
    ++c->new_group_members;
    return true;
}
static bool group(void *x,size_t g,int32_t difficulty,MarvelCookedBytes name,int32_t type)
{
    MarvelStage01TypedCatalog *c=x;
    if (g!=c->group_count||c->group_count>=c->group_capacity) return false;
    c->groups[c->group_count++]=(MarvelStage01TypedGroup){
        name,c->member_count-c->new_group_members,c->new_group_members,difficulty,type
    };
    c->new_group_members=0;
    return true;
}
bool marvel_stage01_typed_catalog_bind(MarvelStage01TypedCatalog *c,MarvelCookedSceneOps *o)
{
    if (!c||!o||!c->objects||!c->fields||!c->groups||!c->members) return false;
    c->object_count=c->field_count=c->group_count=c->member_count=c->new_group_members=0;
    c->staged=false;
    *o=(MarvelCookedSceneOps){.ctx=c,.read_native_row=row,.group_member=member,.group_complete=group};
    return true;
}
const MarvelCookedRoleField *marvel_stage01_typed_scalar(const MarvelStage01TypedCatalog *c,
                                               const MarvelStage01TypedActor *a,const char *owner,const char *name)
{
    if (!c||!a||!owner||!name||!c->fields||a->first_field>c->field_count||
        a->field_count>c->field_count-a->first_field)
        return NULL;
    for (size_t i=0;i<a->field_count;++i) {
        const MarvelCookedRoleField *v=c->fields+a->first_field+i;
        if (!v->depth&&v->owner&&v->name&&!strcmp(v->owner,owner)&&!strcmp(v->name,name))
            return v;
    }
    return NULL;
}
