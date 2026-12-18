#include "stock_native_playfield_boot.h"
#include <string.h>

static bool list_ok(const MarvelStockActorList *l)
{return l&&l->rows&&l->count<=l->capacity;}

bool marvel_stock_native_go_layer_init(const MarvelStockActorList *l,const MarvelNativeLayerBoot *o)
{
    if(!list_ok(l)||!o||!o->actor||!o->initialized||!o->layer_base||
       !o->layer_base(o->ctx,MARVEL_NATIVE_LAYER_INIT)) return false;
    for(size_t i=0;i<l->count;++i){
        bool has_init;
        if(!l->rows[i]||!o->initialized(o->ctx,l->rows[i]->actor,&has_init)) return false;
        if(!has_init&&!o->actor(o->ctx,l->rows[i]->actor,MARVEL_BOOT_ACTOR_INIT)) return false;
    }
    return true;
}

bool marvel_stock_native_go_layer_load(const MarvelStockActorList *l,const MarvelNativeLayerBoot *o)
{
    if(!list_ok(l)||!o||!o->actor||!o->layer_base||
       !o->layer_base(o->ctx,MARVEL_NATIVE_LAYER_LOAD)) return false;
    for(size_t i=0;i<l->count;++i)
        if(!l->rows[i]||!o->actor(o->ctx,l->rows[i]->actor,MARVEL_BOOT_ACTOR_LOAD)) return false;
    return true;
}

bool marvel_stock_native_go_layer_reset(MarvelStockActorList *l,const MarvelStockActorListOps *m,
                                       const MarvelNativeLayerBoot *o)
{
    MarvelLayerBootBounds b;
    if(!list_ok(l)||!m||!m->uninit||!m->set_scene||!o||!o->actor||!o->layer_base||
       !o->needs_visibility||!o->clear_names||!o->collision_layer_rect||!o->set_collision_layer_bounds||
       !o->clear_override_bounds||!o->set_bounds_dirty||
       !o->layer_base(o->ctx,MARVEL_NATIVE_LAYER_RESET)||!o->clear_names(o->ctx)||
       !o->collision_layer_rect(o->ctx,&b)||!o->set_collision_layer_bounds(o->ctx,b)||
       !o->clear_override_bounds(o->ctx)||!o->set_bounds_dirty(o->ctx,false)) return false;
    /* The source offsets a local Rectangle copy; it never writes that copy
     * back to CollisionLayerBounds. Do not pre-offset the retained rectangle. */
    for(size_t n=l->count;n;){
        size_t i=--n;
        if(i>=l->count||!l->rows[i]) return false;
        MarvelStockActorRow *row=l->rows[i];
        if(row->saveable) continue;
        /* Reset uses virtual Unspawn for unsaved pool rows. The ordinary
         * PostTick ProcessRemoval path uses virtual Disposed(true) instead. */
        if(!(row->pooled?o->actor(o->ctx,row->actor,MARVEL_BOOT_ACTOR_UNSPAWN):
                         m->uninit(m->ctx,row->actor))) return false;
        if(i>=l->count||l->rows[i]!=row) return false;
        --l->count;
        if(i<l->count) memmove(l->rows+i,l->rows+i+1,(l->count-i)*sizeof *l->rows);
        l->rows[l->count]=NULL;
    }
    for(size_t n=l->count;n;){
        const size_t i=--n;
        if(i>=l->count||!l->rows[i]) return false;
        const MarvelStockActorRow *row=l->rows[i];
        if(row->saveable&&(!m->set_scene(m->ctx,row->actor)||
                           !o->actor(o->ctx,row->actor,MARVEL_BOOT_ACTOR_RESET))) return false;
    }
    for(size_t n=l->count;n;){
        const size_t i=--n;
        if(i>=l->count||!l->rows[i]) return false;
        const MarvelStockActorRow *row=l->rows[i];
        if(row->saveable&&!o->actor(o->ctx,row->actor,MARVEL_BOOT_ACTOR_POST_RESET)) return false;
    }
    const size_t visibility_count=l->count;
    for(size_t i=0;i<visibility_count;++i){
        bool needs;
        if(l->count!=visibility_count||!l->rows[i]||
           !o->needs_visibility(o->ctx,l->rows[i]->actor,&needs)||
           (needs&&!o->actor(o->ctx,l->rows[i]->actor,MARVEL_BOOT_ACTOR_VISIBILITY))) return false;
    }
    return l->count==visibility_count;
}

bool marvel_stock_native_playfield_init(MarvelStockActorList *l,const MarvelStockActorListOps *m,
                                        const MarvelNativeLayerBoot *go,const MarvelNativePlayfieldBoot *p)
{
    bool shadow,is_3d;
    if(!list_ok(l)||!m||!go||!p||!p->read_live_setup||!p->playfield||!p->owned_overlays||
       !p->layer_count||!p->layer_at||!p->layer_init||!p->hide_collision_tile||
       !p->read_live_setup(p->ctx,&shadow,&is_3d)) return false;
    if(!shadow&&(!p->playfield(p->ctx,MARVEL_BOOT_ALLOCATE_SHADOW_TARGET,0.f)||
                 !p->playfield(p->ctx,MARVEL_BOOT_BIND_RENDER_LIST_SHADOW,0.f))) return false;
    MarvelStockActorRow *bg=NULL,*fg=NULL;
    if(!p->owned_overlays(p->ctx,&bg,&fg)||!bg||!fg||bg==fg||bg->actor==fg->actor||
       !bg->saveable||!fg->saveable||bg->pooled||fg->pooled||
       !marvel_stock_actor_list_insert(l,m,0,bg,false)||
       !marvel_stock_actor_list_insert(l,m,0,fg,false)) return false;
    bool went_through_objects=false;
    for(size_t i=0;i<p->layer_count(p->ctx);++i){
        MarvelStage01Id id;
        bool is_objects,is_collision;
        if(!p->layer_at(p->ctx,i,&id,&is_objects,&is_collision)||!id) return false;
        if(is_objects){
            if(went_through_objects||is_collision||!marvel_stock_native_go_layer_init(l,go)) return false;
            went_through_objects=true;
        } else if(!p->layer_init(p->ctx,id)) return false;
        if(is_collision&&!p->hide_collision_tile(p->ctx,id)) return false;
    }
    return went_through_objects&&p->playfield(p->ctx,MARVEL_BOOT_POPULATE_TILESETS,0.f)&&
           p->playfield(p->ctx,MARVEL_BOOT_CLEAR_TILE_FREEZE,0.f)&&
           p->playfield(p->ctx,MARVEL_BOOT_UPDATE_TILESETS,0.f)&&
           (!is_3d||p->playfield(p->ctx,MARVEL_BOOT_GENERATE_HEIGHTMAP,0.f))&&
           p->playfield(p->ctx,MARVEL_BOOT_ENABLE_SHADOWS,0.f);
}

bool marvel_stock_native_playfield_reset(MarvelStockActorList *l,const MarvelStockActorListOps *m,
                                         const MarvelNativeLayerBoot *go,const MarvelNativePlayfieldBoot *p)
{
    if(!list_ok(l)||!m||!go||!p||!p->playfield||!p->layer_count||!p->layer_at||!p->layer_reset||
       !p->playfield(p->ctx,MARVEL_BOOT_CLEAR_TILE_FREEZE,0.f)||
       !p->playfield(p->ctx,MARVEL_BOOT_CLEAR_HIDE_OVERLAY_LAYER,0.f)) return false;
    bool went_through_objects=false;
    for(size_t i=0;i<p->layer_count(p->ctx);++i){
        MarvelStage01Id id;
        bool is_objects,is_collision;
        if(!p->layer_at(p->ctx,i,&id,&is_objects,&is_collision)||!id) return false;
        if(is_objects){
            if(went_through_objects||is_collision||!marvel_stock_native_go_layer_reset(l,m,go)) return false;
            went_through_objects=true;
        } else if(!p->layer_reset(p->ctx,id)) return false;
    }
    return went_through_objects;
}

bool marvel_stock_stage_playfield_step(const MarvelNativeStagePlayfield *s,MarvelStage01Step step)
{
    if(!s) return false;
    switch(step){
    case MARVEL_NY_PLAYFIELD_INIT:
        return marvel_stock_native_playfield_init(s->list,s->mutations,s->objects,s->playfield);
    case MARVEL_NY_PLAYFIELD_RESET:
        return marvel_stock_native_playfield_reset(s->list,s->mutations,s->objects,s->playfield);
    default: return false;
    }
}
