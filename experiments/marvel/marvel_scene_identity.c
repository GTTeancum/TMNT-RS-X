#include "marvel_scene_identity.h"

static bool admitted(const Scene *s,const SceneObject *o)
{
    if(!s||!o||s->objectCount<0||s->objectCount>SCENE_MAX_OBJECTS) return false;
    /* On this lifecycle edge no dereference of a stale borrowed address.
     * Native objects move to earlier indexes when another object is removed. */
    for(int i=0;i<s->objectCount;++i) if(s->objects[i]==o) return true;
    return false;
}

bool marvel_scene_identity_bind(MarvelSceneIdentityOwner *v,SceneObject *o,MarvelSceneIdentity *out)
{
    uint64_t life;
    if(!v||!out||!v->slots||!v->capacity||v->capacity>UINT32_MAX||!v->serial||!v->read_lifetime||
       !admitted(v->scene,o)||!v->read_lifetime(v->ctx,v->scene,o,&life)||!life)
        return false;
    size_t open=v->capacity;
    for(size_t i=0;i<v->capacity;++i){
        MarvelSceneIdentitySlot *s=v->slots+i;
        if(!s->id){
            if(open==v->capacity) open=i;
            continue;
        }
        if(s->body!=o) continue;
        if(s->owner_lifetime!=life) return false;
        *out=s->id;
        return true;
    }
    if(open==v->capacity||*v->serial>=UINT32_MAX) return false;
    ++*v->serial;
    const MarvelSceneIdentity id=(*v->serial<<32)|((uint64_t)open+1);
    v->slots[open]=(MarvelSceneIdentitySlot){.body=o,.owner_lifetime=life,.id=id};
    *out=id;
    return true;
}

bool marvel_scene_identity_resolve(const MarvelSceneIdentityOwner *v,MarvelSceneIdentity id,SceneObject **out)
{
    const uint32_t slot=(uint32_t)id;
    if(!v||!slot||!out||!v->slots||!v->scene||!v->read_lifetime||
       slot>v->capacity||v->scene->objectCount<0||v->scene->objectCount>SCENE_MAX_OBJECTS)
        return false;
    const MarvelSceneIdentitySlot *s=v->slots+(slot-1u);
    uint64_t life;
    if(s->id!=id||!s->body||!v->read_lifetime(v->ctx,v->scene,s->body,&life)||life!=s->owner_lifetime)
        return false;
    const int i=s->body->index; /* only after the actual lifetime was proven */
    if(i<0||i>=v->scene->objectCount||v->scene->objects[i]!=s->body) return false;
    *out=s->body;
    return true;
}

bool marvel_scene_identity_retire(MarvelSceneIdentityOwner *v,SceneObject *o,uint64_t life)
{
    if(!v||!v->slots||!o||!life) return false;
    for(size_t i=0;i<v->capacity;++i){
        MarvelSceneIdentitySlot *s=v->slots+i;
        if(!s->id||s->body!=o) continue;
        if(s->owner_lifetime!=life) return false;
        *s=(MarvelSceneIdentitySlot){0};
        return true;
    }
    return true;
}
