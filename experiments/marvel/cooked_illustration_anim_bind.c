#include "cooked_illustration_anim_bind.h"
#include <math.h>
#include <string.h>

static bool same_key(MarvelCookedBytes a,MarvelCookedBytes b)
{
    if(!a.data||!b.data||!a.size||a.size!=b.size) return false;
    for(size_t i=0;i<a.size;++i) {
        uint8_t x=a.data[i],y=b.data[i];
        if(x=='\\') x='/';
        if(y=='\\') y='/';
        if(x!=y) return false;
    }
    return true;
}
static bool same_guid(MarvelCookedGuid a,MarvelCookedGuid b)
{return memcmp(a.identity,b.identity,sizeof a.identity)==0;}
static bool fault(MarvelNYIllustrationGroup *g)
{g->failed=true;return false;}
static bool ops_ok(const MarvelNYIllustrationOps *o)
{
    return o&&o->shared_asset&&o->allocate_cast&&o->cast_get&&o->cast_alpha&&o->cast_visible&&o->cast_offset&&
        o->cast_initial_position&&o->cast_position_changed&&o->allocate_animator&&
        o->animator_audio_messages&&o->set_animator_audio_messages&&o->assign_animator_asset&&
        o->animator_init&&o->animator_reset&&o->bind_start_animation_source&&o->animator_clip&&
        o->animator_position&&o->animator_hflip&&o->animator_get&&o->animator_rgba&&o->animator_tick;
}
static bool vec(const float x[3])
{return x&&isfinite(x[0])&&isfinite(x[1])&&isfinite(x[2]);}
static bool view(const MarvelNYIllustrationGroup *g,const MarvelNYIllustrationOps *o,
                 const MarvelNYIllustrationCast *c,MarvelNYIllustrationAnimatorView *v)
{
    *v=(MarvelNYIllustrationAnimatorView){0};
    return c->ready&&o->animator_get(o->ctx,c->animator,v)&&v->asset==g->shared.id&&
           !v->override_texture;
}
static bool valid(const MarvelNYIllustrationGroup *g,const MarvelNYIllustrationOps *o)
{return g&&g->ready&&!g->failed&&ops_ok(o);}
static size_t find_cast(const MarvelNYIllustrationGroup *g,MarvelStage01Id id)
{
    if(id) for(size_t i=0;i<g->next_cast;++i) if(g->casts[i].cast==id) return i;
    return g->cast_count;
}

bool marvel_ny_illustration_prepare(MarvelNYIllustrationGroup *g,const MarvelNYCutProgram *p,MarvelStage01Id owner,
                                  MarvelNYIllustrationCast *storage,size_t cap,const MarvelNYIllustrationOps *o)
{
    if(!g||g->ready||g->failed||!p||!p->prepared||!p->casts||!p->cast_count||
       p->cast_count>cap||!storage||!owner||!ops_ok(o)) return false;
    const MarvelCookedBytes key=p->casts[0].authored.animation_set;
    MarvelNYIllustrationAssetRef a={0};
    if(!key.data||!key.size||!o->shared_asset(o->ctx,key,&a)||!a.id||!same_key(a.logical_key,key)||
       !a.catalog||!a.catalog->nclips||!a.catalog->ntextures||a.catalog->meta.base_texture_count<0)
        return false;
    for(size_t i=0;i<p->cast_count;++i) {
        const MarvelCookedCutsceneCast *c=&p->casts[i].authored;
        MarvelCookedClip clip;
        int32_t index;
        if(c->kind!=MARVEL_COOKED_CAST_ANIMATION||c->render_flash_texture||
           !same_key(c->animation_set,key)||!c->start_animation.size||
           !vec(c->initial_position)||!vec(c->position)||!isfinite(c->alpha)||
           !marvel_stock_animation_lookup(a.catalog,c->start_animation,&index)||
           !marvel_stock_animation_clip(a.catalog,index,&clip)||!clip.frame_count)
            return false;
        storage[i]=(MarvelNYIllustrationCast){.authored=*c,.start_clip=index};
    }
    *g=(MarvelNYIllustrationGroup){.casts=storage,.cast_count=p->cast_count,.owner=owner,.shared=a,.ready=true};
    return true;
}

bool marvel_ny_illustration_init_cast(MarvelNYIllustrationGroup *g,const MarvelNYIllustrationOps *o,
                                   const MarvelCookedCutsceneCast *d,MarvelStage01Id *out)
{
    if(!valid(g,o)||!d||!out||g->next_cast>=g->cast_count) return false;
    MarvelNYIllustrationCast *c=g->casts+g->next_cast;
    if(!same_guid(d->id,c->authored.id)) return fault(g);
    if(!o->allocate_cast(o->ctx,g->owner,&c->authored,&c->cast)||!c->cast||
       !o->cast_alpha(o->ctx,c->cast,c->authored.alpha)||
       !o->allocate_animator(o->ctx,c->cast,&c->animator)||!c->animator)
        return fault(g);
    for(size_t i=0;i<g->next_cast;++i)
        if(c->cast==g->casts[i].cast||c->animator==g->casts[i].animator) return fault(g);
    bool enabled=false;
    if(!o->animator_audio_messages(o->ctx,c->animator,&enabled)||
       !o->set_animator_audio_messages(o->ctx,c->animator,false)) return fault(g);
    const bool assigned=o->assign_animator_asset(o->ctx,c->animator,&g->shared);
    /* Source suppresses initial frame-audio side effects during assignment only. */
    if(!o->set_animator_audio_messages(o->ctx,c->animator,enabled)||!assigned||
       !o->animator_hflip(o->ctx,c->animator,c->authored.horizontal_flipped)||
       !o->cast_initial_position(o->ctx,c->cast,c->authored.initial_position)||
       !o->animator_position(o->ctx,c->animator,c->authored.position)||
       !o->cast_position_changed(o->ctx,c->cast)||
       !o->animator_init(o->ctx,c->animator)||
       !o->bind_start_animation_source(o->ctx,c->cast,c->animator,c->authored.start_animation))
        return fault(g);
    c->ready=true;
    *out=c->cast;
    ++g->next_cast;
    return true;
}

static uint8_t channel(float c)
{
    if(c<=0.f) return 0;
    if(c>=255.f) return 255;
    return isfinite(c)?(uint8_t)c:0;
}
static bool anim_alpha(const MarvelNYIllustrationGroup *g,const MarvelNYIllustrationOps *o,
                       const MarvelNYIllustrationCast *c,float alpha)
{
    MarvelNYIllustrationAnimatorView v;
    if(!view(g,o,c,&v)) return false;
    uint8_t rgba[4];
    for(size_t i=0;i<3;++i) rgba[i]=channel(((float)v.rgba[i]/255.f)*255.f);
    rgba[3]=channel(alpha*255.f);
    return o->animator_rgba(o->ctx,c->animator,rgba);
}
bool marvel_ny_illustration_set_alpha(MarvelNYIllustrationGroup *g,const MarvelNYIllustrationOps *o,
                                    MarvelStage01Id id,float a)
{
    if(!valid(g,o)||!isfinite(a)) return false;
    size_t i=find_cast(g,id);
    if(i==g->cast_count) return false;
    MarvelNYIllustrationCast *c=g->casts+i;
    if(!o->cast_alpha(o->ctx,id,a)||!anim_alpha(g,o,c,a)) return fault(g);
    return true;
}
bool marvel_ny_illustration_set_visible(MarvelNYIllustrationGroup *g,const MarvelNYIllustrationOps *o,
                                      MarvelStage01Id id,bool v)
{
    if(!valid(g,o)) return false;
    size_t i=find_cast(g,id);
    if(i==g->cast_count) return false;
    if(!o->cast_visible(o->ctx,id,v)) return fault(g);
    return true;
}
bool marvel_ny_illustration_set_position(MarvelNYIllustrationGroup *g,const MarvelNYIllustrationOps *o,
                                       MarvelStage01Id id,const float xyz[3])
{
    if(!valid(g,o)||!vec(xyz)) return false;
    size_t i=find_cast(g,id);
    if(i==g->cast_count) return false;
    /* AnimationCast Position setter takes Vector3 but Animator.SetPosition
     * drops Z; do not pass an independent depth or initial position here. */
    return (o->animator_position(o->ctx,g->casts[i].animator,xyz)&&o->cast_position_changed(o->ctx,id))||fault(g);
}
bool marvel_ny_illustration_reset_cast(MarvelNYIllustrationGroup *g,const MarvelNYIllustrationOps *o,MarvelStage01Id id)
{
    if(!valid(g,o)) return false;
    size_t i=find_cast(g,id);
    if(i==g->cast_count) return false;
    MarvelNYIllustrationCast *c=g->casts+i;
    const float zero[3]={0};
    MarvelNYIllustrationCastView cast_view={0};
    /* Base Cast.Reset zeros actual Position, not serialized InitialPosition.
     * Animator.Reset is still separate; it may restore visual/clock config. */
    if(!marvel_ny_illustration_set_visible(g,o,id,c->authored.start_visible)||
       !o->cast_offset(o->ctx,id,zero)||
       !marvel_ny_illustration_set_position(g,o,id,zero)||
       !marvel_ny_illustration_set_alpha(g,o,id,1.f)||
       !o->animator_reset(o->ctx,c->animator)||
       !o->animator_clip(o->ctx,c->animator,c->start_clip)||
       !o->animator_hflip(o->ctx,c->animator,c->authored.start_horizontal_flipped)||
       !o->cast_get(o->ctx,id,&cast_view)||!isfinite(cast_view.alpha)||
       !anim_alpha(g,o,c,cast_view.alpha))
        return fault(g);
    return true;
}
bool marvel_ny_illustration_get_cast(const MarvelNYIllustrationGroup *g,const MarvelNYIllustrationOps *o,
                                   MarvelStage01Id id,MarvelNYCutView *out)
{
    if(!valid(g,o)||!out) return false;
    size_t i=find_cast(g,id);
    if(i==g->cast_count) return false;
    const MarvelNYIllustrationCast *c=g->casts+i;
    MarvelNYIllustrationAnimatorView v;
    MarvelNYIllustrationCastView cv={0};
    if(!view(g,o,c,&v)||!o->cast_get(o->ctx,id,&cv)) return false;
    MarvelNYCutView r={.animator=c->animator,.animation_finished=v.finished,.can_do=true,
                      .position={v.position[0],v.position[1],0.f},.alpha=cv.alpha};
    memcpy(r.anim_rgba,v.rgba,4);
    *out=r;
    return true;
}
bool marvel_ny_illustration_tick_cast(MarvelNYIllustrationGroup *g,const MarvelNYIllustrationOps *o,MarvelStage01Id id,float dt)
{
    if(!valid(g,o)||!isfinite(dt)||dt<0.f) return false;
    size_t i=find_cast(g,id);
    if(i==g->cast_count) return false;
    const MarvelNYIllustrationCast *c=g->casts+i;
    MarvelNYIllustrationCastView cv={0};
    if(!o->cast_get(o->ctx,id,&cv)) return fault(g);
    return !cv.visible||o->animator_tick(o->ctx,c->animator,dt)||fault(g);
}

bool marvel_ny_illustration_draw_metadata(const MarvelNYIllustrationGroup *g,const MarvelNYIllustrationOps *o,
                    const float origin[3],const float render_offset[2],float depth,
                    MarvelNYIllustrationDrawMeta *out,size_t cap,size_t *count)
{
    if(!valid(g,o)||g->next_cast!=g->cast_count||!vec(origin)||!render_offset||
       !isfinite(render_offset[0])||!isfinite(render_offset[1])||!isfinite(depth)||!out||!count)
        return false;
    const MarvelStockAnimCatalog *a=g->shared.catalog;
    const float x=origin[0]+render_offset[0],y=origin[1]+render_offset[1];
    size_t n=0;
    for(size_t i=0;i<g->cast_count;++i) {
        const MarvelNYIllustrationCast *c=g->casts+i;
        MarvelNYIllustrationCastView cv={0};
        if(!o->cast_get(o->ctx,c->cast,&cv)) return false;
        if(!cv.visible) continue;
        if(cv.render_flash_texture||!vec(cv.offset)) return false;
        MarvelNYIllustrationAnimatorView v;
        if(!view(g,o,c,&v)) return false;
        if(!v.visible_and_rendered) continue;
        MarvelCookedClip clip;
        if(!marvel_stock_animation_clip(a,v.clip,&clip)||!clip.frame_count||
           v.frame<0||v.texture_variant<0)
            return false;
        const int32_t selected_frame=(size_t)v.frame<clip.frame_count?v.frame:(int32_t)(clip.frame_count-1u);
        const MarvelStockAnimFrameRecord *f=marvel_stock_animation_frame(a,v.clip,selected_frame);
        if(!f) return false;
        if(f->value.atlas_rect.w<=0) continue;
        if(n==cap) return false;
        /* Stock TryGetDrawArguments keeps ordered texture slots (duplicate
         * filenames are still distinct); oversized calculated slot maps to 0. */
        const uint64_t slot=(uint64_t)v.texture_variant*(uint64_t)a->meta.base_texture_count+f->value.texture_id;
        if(slot>(uint64_t)INT32_MAX) return false; /* owned branch cannot overflow */
        const size_t texture_slot=slot<a->ntextures?(size_t)slot:0u;
        MarvelNYIllustrationDrawMeta m={
            .cast_ordinal=i,.texture_slot=texture_slot,.cast=c->cast,.animator=c->animator,
            .asset=g->shared.id,.clip=v.clip,.frame=selected_frame,.shader_palette=v.shader_palette,
            .texture_filename=a->textures[texture_slot],.atlas_rect=f->value.atlas_rect,
            .position={(v.position[0]+x)+cv.offset[0],(v.position[1]+y)+cv.offset[1]},
            .origin={-f->value.x,-f->value.y},.depth=depth,.scale=v.scale,.rotation=v.rotation
        };
        if(v.hflip) {
            m.sprite_effects|=1u;
            m.origin[0]=(float)m.atlas_rect.w-m.origin[0];
            m.rotation=-m.rotation;
        }
        if(v.vflip) {
            m.sprite_effects|=2u;
            m.origin[1]=(float)m.atlas_rect.h-m.origin[1];
        }
        memcpy(m.rgba,v.rgba,4);
        out[n++]=m;
    }
    *count=n;
    return true;
}
