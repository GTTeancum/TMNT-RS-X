#include "marvel_native_spawn_binding.h"

#include <string.h>

static bool is_empty_guid(MarvelExtId id)
{
    const uint8_t empty[16]={0};
    return memcmp(id.bytes,empty,sizeof empty)==0;
}

bool marvel_spawn_catalog_lookup(void *owner,MarvelExtId id,MarvelSpawnRecipeView *out)
{
    const MarvelSpawnRecipeCatalog *c=owner;
    if(!c||!out||(c->recipe_count&&!c->recipes)||(c->action_count&&!c->actions)||
       (c->text_pool.size&&!c->text_pool.data)) return false;
    *out=(MarvelSpawnRecipeView){0};
    for(size_t i=0;i<c->recipe_count;++i){
        const MarvelExtSpawnRecipeIndex *r=c->recipes+i;
        if(memcmp(r->id.bytes,id.bytes,sizeof id.bytes)) continue;
        const MarvelExtRows range=r->actions;
        if(range.first>c->action_count||range.count>c->action_count-range.first) return false;
        *out=(MarvelSpawnRecipeView){.actions=range.count?c->actions+range.first:NULL,
            .text_pool=c->text_pool,.count=range.count,.found=true};
        return true;
    }
    return true;
}

static MarvelSpawnBindStatus add_recipe(MarvelSpawnRecipeLookup lookup,void *ctx,MarvelExtId id,
    MarvelNativeSpawnOp *ops,size_t capacity,MarvelSpawnInstalledProgram *p)
{
    MarvelSpawnRecipeView recipe={0};
    if(!lookup(ctx,id,&recipe)) return MARVEL_SPAWN_BIND_LOOKUP_ERROR;
    if(!recipe.found) {
        ++p->unresolved_ids;
        return MARVEL_SPAWN_BIND_OK;
    }
    if(recipe.count&&!recipe.actions) return MARVEL_SPAWN_BIND_INVALID;
    if(recipe.count>capacity-p->count) return MARVEL_SPAWN_BIND_NO_CAPACITY;
    p->installed=true;
    for(size_t i=0;i<recipe.count;++i) {
        const MarvelNativeSpawnStatus rc=marvel_native_spawn_translate(&recipe.actions[i],recipe.text_pool,ops+p->count);
        if(rc!=MARVEL_NATIVE_SPAWN_OK&&rc!=MARVEL_NATIVE_SPAWN_MARKER)
            return rc==MARVEL_NATIVE_SPAWN_UNSUPPORTED?MARVEL_SPAWN_BIND_UNSUPPORTED:MARVEL_SPAWN_BIND_INVALID;
        ++p->count;
    }
    /* Native AddRange then forward removal after each recipe. Since it
     * increments i even after removing, adjacent later markers are not
     * silently normalized away by this pass. */
    bool seen_marker=false;
    for(size_t i=0;i<p->count;++i) {
        if(ops[i].decoded.kind!=MARVEL_EXT_SPAWN_TRIGGER) continue;
        if(seen_marker) {
            --p->count;
            if(i<p->count) memmove(ops+i,ops+i+1,(p->count-i)*sizeof *ops);
        }
        else seen_marker=true;
    }
    return MARVEL_SPAWN_BIND_OK;
}

MarvelSpawnBindStatus marvel_bind_enemy_spawn_program(MarvelSpawnRecipeLookup lookup,void *ctx,
    const MarvelExtId *refs,size_t ref_count,const MarvelExtId *legacy,
    MarvelNativeSpawnOp *ops,size_t capacity,MarvelSpawnInstalledProgram *out)
{
    if(!lookup||!out||(!refs&&ref_count)||(!ops&&capacity)||ref_count==SIZE_MAX||
       capacity>SIZE_MAX/sizeof *ops) return MARVEL_SPAWN_BIND_INVALID;
    *out=(MarvelSpawnInstalledProgram){0};
    MarvelSpawnInstalledProgram p={.ops=ops};
    for(size_t i=0;i<ref_count;++i) {
        const MarvelSpawnBindStatus rc=add_recipe(lookup,ctx,refs[i],ops,capacity,&p);
        if(rc!=MARVEL_SPAWN_BIND_OK) return rc;
    }
    /* SetupSpawnSequence appends the former singular ID to the list. The
     * actual decoded owner clears the legacy field only at installation. */
    if(legacy&&!is_empty_guid(*legacy)) {
        const MarvelSpawnBindStatus rc=add_recipe(lookup,ctx,*legacy,ops,capacity,&p);
        if(rc!=MARVEL_SPAWN_BIND_OK) return rc;
    }
    *out=p;
    return MARVEL_SPAWN_BIND_OK;
}

const MarvelNativeSpawnOp *marvel_current_spawn_op(const MarvelSpawnInstalledProgram *p,
                                                   MarvelSpawnCursorObservation v)
{
    return p&&p->installed&&p->ops&&v.set&&v.index<p->count?p->ops+v.index:NULL;
}

bool marvel_spawn_player_done(const MarvelSpawnInstalledProgram *p,MarvelSpawnCursorObservation v,
                              bool native_current_action_done)
{
    return p&&p->installed&&v.set&&v.index>=p->count&&native_current_action_done;
}

bool marvel_spawn_outer_requests_idle(const Enemy *e,const MarvelSpawnInstalledProgram *p,
    MarvelSpawnCursorObservation v,bool authority,bool native_current_action_done)
{
    if(!e||!p) return false;
    /* The native Spawning no-player case requests Idle directly; when
     * installed, it requires both authority and the main FSM's latch. */
    return !p->installed||(authority&&!e->c.stateChanged&&
           marvel_spawn_player_done(p,v,native_current_action_done));
}
