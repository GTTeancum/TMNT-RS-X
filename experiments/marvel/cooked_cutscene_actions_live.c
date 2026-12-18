#include "cooked_cutscene_actions_live.h"
#include <math.h>
#include <string.h>

typedef struct Decode {
    MarvelNYCutProgram p;
    const MarvelNYCutBuffers *b;
    size_t remaining;
    bool open,finished;
} Decode;

static bool all_zero(MarvelCookedGuid g)
{
    for(size_t i=0;i<sizeof g.identity;++i) if(g.identity[i]) return false;
    return true;
}
static bool eq(MarvelCookedGuid a,MarvelCookedGuid b)
{return !memcmp(a.identity,b.identity,sizeof a.identity);}
static bool src_cast(void *ctx,size_t i,const MarvelCookedCutsceneCast *c)
{
    Decode *d=ctx;
    if(d->open||i!=d->p.cast_count||i>=d->b->casts_size||all_zero(c->id)) return false;
    for(size_t j=0;j<i;++j) if(eq(d->p.casts[j].authored.id,c->id)) return false;
    d->p.casts[i]=(MarvelNYCutCast){.authored=*c};
    ++d->p.cast_count;
    return true;
}
static bool src_chapter(void *ctx,size_t i,size_t n)
{
    Decode *d=ctx;
    if(d->open||i!=d->p.chapter_count||i>=d->b->chapters_size||n>d->b->actions_size-d->p.action_count)
        return false;
    d->p.chapters[i]=(MarvelNYCutChapter){.first=d->p.action_count,.count=n};
    ++d->p.chapter_count;
    d->remaining=n;
    d->open=true;
    return true;
}
static bool supported(const MarvelCookedCutsceneAction *a)
{
    switch(a->kind) {
    case MARVEL_COOKED_CUT_SPAWN_PLAYER: case MARVEL_COOKED_CUT_TELEPORT: case MARVEL_COOKED_CUT_SET_ACTIVE:
    case MARVEL_COOKED_CUT_SET_VISIBLE: case MARVEL_COOKED_CUT_PLAY_SFX: case MARVEL_COOKED_CUT_PLAY_ANIMATION:
    case MARVEL_COOKED_CUT_PLAY_MUSIC: case MARVEL_COOKED_CUT_SET_ANIM_COLOR:
        return true;
    case MARVEL_COOKED_CUT_SET_ALPHA: return isfinite(a->u.alpha);
    case MARVEL_COOKED_CUT_WAIT: return isfinite(a->u.duration)&&a->u.duration>=0.f;
    case MARVEL_COOKED_CUT_TRANSLATE:
        return isfinite(a->u.translation.duration)&&a->u.translation.duration>0.f&&
               a->u.translation.ease_direction>=0&&a->u.translation.ease_direction<=2&&
               a->u.translation.ease_type>=0&&a->u.translation.ease_type<=6;
    case MARVEL_COOKED_CUT_FOLLOW_PATH:
        return isfinite(a->u.path.duration)&&a->u.path.duration>0.f&&
               a->u.path.ease_direction>=0&&a->u.path.ease_direction<=2&&
               a->u.path.ease_type>=0&&a->u.path.ease_type<=6;
    case MARVEL_COOKED_CUT_ALPHA_FADE: case MARVEL_COOKED_CUT_COLOR_FADE:
        return isfinite(a->u.fade.duration)&&a->u.fade.duration>0.f;
    case MARVEL_COOKED_CUT_SCREEN_FADE:
        return isfinite(a->u.fade.duration)&&a->u.fade.duration>=0.f&&
               (a->u.fade.mode==0||a->u.fade.mode==1);
    default: return false;
    }
}
static bool src_action(void *ctx,size_t ch,size_t i,const MarvelCookedCutsceneAction *a)
{
    Decode *d=ctx;
    if(!d->open||!d->remaining||ch+1!=d->p.chapter_count||
       i!=d->p.chapters[ch].count-d->remaining||!supported(a)) return false;
    d->p.actions[d->p.action_count++]=(MarvelNYCutAction){.authored=*a};
    --d->remaining;
    return true;
}
static bool src_voice(void *ctx,size_t ch,size_t i,size_t k,const MarvelCookedVoice *v)
{(void)ctx;(void)ch;(void)i;(void)k;(void)v;return false;} /* separate Enviro actor runtime */
static bool src_chapter_end(void *ctx,size_t ch,MarvelCookedBytes name)
{
    Decode *d=ctx;
    if(!d->open||d->remaining||ch+1!=d->p.chapter_count) return false;
    d->p.chapters[ch].name=name;
    d->open=false;
    return true;
}
static bool src_finish(void *ctx,bool ready)
{
    Decode *d=ctx;
    if(d->open) return false;
    d->p.stored_wait=ready;
    d->finished=true;
    return true;
}
bool marvel_ny_cut_program_read(MarvelCookedBytes data,const MarvelNYCutBuffers *b,MarvelNYCutProgram *out,
                                MarvelCookedActionIssue *issue)
{
    if(!b||!out||!b->casts||!b->chapters||!b->actions) return false;
    Decode d={.p={.casts=b->casts,.chapters=b->chapters,.actions=b->actions},.b=b};
    const MarvelCookedCutsceneOps o={&d,src_cast,src_chapter,src_action,src_voice,src_chapter_end,src_finish};
    if(marvel_cooked_cutscene_read(data,&o,issue)!=MARVEL_COOKED_ACTION_OK||!d.finished) return false;
    d.p.prepared=true;
    *out=d.p;
    return true;
}
static bool valid_ops(const MarvelNYCutOps *o)
{
    return o&&o->init_cast&&o->reset_prefix&&o->reset_cast&&o->clear_reset_lock_owner&&o->get_cast&&o->cast_tick&&o->cast_post&&o->set_position&&
        o->set_visible&&o->set_active&&o->set_alpha&&o->set_anim_rgba&&o->resolve_player&&o->spawn_player&&
        o->spawn_players&&o->get_curve&&o->sample_curve&&o->resolve_animation&&o->actor_play_animation&&
        o->animator_replay&&o->animator_select&&o->sound_info&&o->sound_request&&o->loop_sound_request&&
        o->sound_playing&&o->music_request&&o->music_playing&&o->screen_fade&&o->screen_is_fading&&o->stop;
}
static bool fail(MarvelNYCutProgram *p) {p->failed=true;return false;}
static const MarvelNYCutCast *lookup(const MarvelNYCutProgram *p,MarvelCookedGuid id)
{
    for(size_t i=0;i<p->cast_count;++i) if(eq(p->casts[i].authored.id,id)) return p->casts+i;
    return NULL;
}
bool marvel_ny_cut_program_init(MarvelNYCutProgram *p,const MarvelNYCutOps *o,MarvelStage01Id owner)
{
    if(!p||p->failed||!p->prepared||p->initialized||!owner||!valid_ops(o)) return false;
    p->owner=owner;
    for(size_t i=0;i<p->cast_count;++i) {
        MarvelNYCutCast *c=p->casts+i;
        if(!o->init_cast(o->ctx,owner,&c->authored,&c->instance)||!c->instance) return fail(p);
        for(size_t j=0;j<i;++j) if(p->casts[j].instance==c->instance) return fail(p);
    }
    p->initialized=true;
    return marvel_ny_cut_program_reset(p,o);
}
bool marvel_ny_cut_program_stop(MarvelNYCutProgram *p,const MarvelNYCutOps *o,bool unlock)
{
    if(!p||p->failed||!p->initialized||!o||!o->stop) return false;
    for(size_t i=0;i<p->action_count;++i) p->actions[i].loop_sound=false;
    p->waiting=false;
    p->exhausted=true;
    return o->stop(o->ctx,p->owner,unlock)||fail(p);
}
bool marvel_ny_cut_program_reset(MarvelNYCutProgram *p,const MarvelNYCutOps *o)
{
    if(!p||p->failed||!p->initialized||!valid_ops(o)) return false;
    if(!o->reset_prefix(o->ctx,p->owner)) return fail(p);
    /* Native Reset action pass precedes the cast pass. Timers are reset by
     * concrete Start, not by the base Action.Reset. Stop(false) clears the
     * looping list without sending #16; the owner field is cleared after. */
    for(size_t i=0;i<p->action_count;++i) p->actions[i].started=false;
    for(size_t i=0;i<p->cast_count;++i) {
        const MarvelNYCutCast *c=p->casts+i;
        if(!o->reset_cast(o->ctx,c->instance,&c->authored)) return fail(p);
    }
    if(!marvel_ny_cut_program_stop(p,o,false)||!o->clear_reset_lock_owner(o->ctx,p->owner)) return fail(p);
    p->cursor=0;
    p->begun=false;
    p->exhausted=false;
    return true;
}
static bool view(const MarvelNYCutOps *o,MarvelStage01Id cast,MarvelNYCutView *v)
{
    *v=(MarvelNYCutView){0};
    return !cast||o->get_cast(o->ctx,cast,v);
}
static uint8_t channel(float v)
{
    if(v<=0.f) return 0;
    if(v>=255.f) return 255;
    return isfinite(v)?(uint8_t)v:0;
}
static float ease_value(int dir,int type,double t)
{
    if(type==0) return t<.5?0.f:1.f;
    if(type==1) return (float)t;
    /* Source Sine uses float-rounded Pi constants promoted to double. */
    const double halfpi=1.5707963705062866,pi=3.1415927410125732;
    if(type==2) {
        if(dir==0) return (float)sin(t*halfpi-halfpi)+1.f;
        if(dir==1) return (float)sin(t*halfpi);
        return (float)(sin(t*pi-halfpi)+1.)/2.f;
    }
    const int power=type-1,sign=(power%2)?1:-1;
    if(dir==0) return (float)pow(t,(double)power);
    if(dir==1) return (float)((double)sign*(pow(t-1.,(double)power)+(double)sign));
    t*=2.;
    if(t<1.) return (float)pow(t,(double)power)/2.f;
    return (float)(((double)sign/2.)*(pow(t-2.,(double)power)+(double)(2*sign)));
}
static bool do_start(MarvelNYCutProgram *p,const MarvelNYCutOps *o,size_t index,bool active_scene)
{
    MarvelNYCutAction *q=p->actions+index;
    const MarvelCookedCutsceneAction *a=&q->authored;
    const MarvelCookedGuid gid=a->kind==MARVEL_COOKED_CUT_PLAY_ANIMATION?a->u.animation.animation_cast:a->base_cast;
    const MarvelNYCutCast *c=lookup(p,gid),*target;
    MarvelNYCutView v,position;
    q->caster=c?c->instance:0;
    q->started=true;
    switch(a->kind) {
    case MARVEL_COOKED_CUT_WAIT: q->timer=0.f;return true;
    case MARVEL_COOKED_CUT_SPAWN_PLAYER: {
        if(!active_scene) return true;
        const float *point=a->u.place.position;
        target=lookup(p,a->u.place.target_cast);
        if(target){
            if(!view(o,target->instance,&position)) return false;
            point=position.position;
        }
        if(!c) {
            if(!all_zero(a->u.place.target_cast)) return true;
            const float zero[3]={0};
            return o->spawn_players(o->ctx,zero,true,true);
        }
        if(c->authored.kind!=MARVEL_COOKED_CAST_PLAYER) return true;
        MarvelStage01Id seat=0,actor=0;
        if(!o->resolve_player(o->ctx,c->instance,c->authored.player_id,&seat,&actor)) return false;
        if(actor||!seat) return true;
        if(!o->spawn_player(o->ctx,seat,point,true,true)) return false;
        return o->resolve_player(o->ctx,c->instance,c->authored.player_id,&seat,&actor);
    }
    case MARVEL_COOKED_CUT_TELEPORT:
        if(!view(o,q->caster,&v)) return false;
        if(!c||!v.can_do) return true;
        if(all_zero(a->u.place.target_cast)) return o->set_position(o->ctx,q->caster,a->u.place.position);
        target=lookup(p,a->u.place.target_cast);
        return !target||(view(o,target->instance,&position)&&o->set_position(o->ctx,q->caster,position.position));
    case MARVEL_COOKED_CUT_TRANSLATE:
        if(!view(o,q->caster,&v)) return false;
        if(c&&v.can_do) {
            memcpy(q->start,v.position,sizeof q->start);
            if(all_zero(a->u.translation.target_cast)) memcpy(q->target,a->u.translation.position,sizeof q->target);
            else {
                target=lookup(p,a->u.translation.target_cast);
                /* Do not substitute a guessed stale _endPosition in this scope. */
                if(!target||!view(o,target->instance,&position)) return false;
                memcpy(q->target,position.position,sizeof q->target);
            }
        }
        q->timer=0.f;
        return true;
    case MARVEL_COOKED_CUT_FOLLOW_PATH:
        if(!view(o,q->caster,&v)) return false;
        if(c&&v.can_do&&!all_zero(a->u.path.target_cast)) {
            target=lookup(p,a->u.path.target_cast);
            if(target&&target->authored.kind!=MARVEL_COOKED_CAST_ANIMATION&&
               !o->get_curve(o->ctx,target->instance,&q->path)) return false;
        }
        q->timer=0.f;
        return true;
    case MARVEL_COOKED_CUT_SET_ACTIVE:
        if(!c||c->authored.kind!=MARVEL_COOKED_CAST_GAME_OBJECT) return true;
        return view(o,q->caster,&v)&&(!v.actor||v.active==a->u.flag||o->set_active(o->ctx,v.actor,a->u.flag));
    case MARVEL_COOKED_CUT_SET_VISIBLE: return !c||o->set_visible(o->ctx,q->caster,a->u.flag);
    case MARVEL_COOKED_CUT_PLAY_ANIMATION:
        if(!view(o,q->caster,&v)) return false;
        if(c&&!v.can_do) return true;
        if(v.animator) {
            int32_t selected,current;
            if(!o->resolve_animation(o->ctx,v.animator,a->u.animation.id,a->u.animation.fallback_name,&selected,&current))
                return false;
            if(v.actor&&v.animated_actor_class) {
                if(!o->actor_play_animation(o->ctx,v.actor,a->u.animation.fallback_name)) return false;
            } else if(selected==current) {
                if(!o->animator_replay(o->ctx,v.animator)) return false;
            } else if(!o->animator_select(o->ctx,v.animator,selected)) return false;
        }
        q->animation_loops=0;
        return true;
    case MARVEL_COOKED_CUT_PLAY_SFX:
        if(!o->sound_info(o->ctx,a->u.sound,&q->loop_sound,&q->sound_index)) return false;
        return q->loop_sound||o->sound_request(o->ctx,a->u.sound);
    case MARVEL_COOKED_CUT_PLAY_MUSIC:
        return o->music_request(o->ctx,a->u.music.id,a->u.music.loop);
    case MARVEL_COOKED_CUT_SCREEN_FADE:
        return o->screen_fade(o->ctx,p->owner,a->u.fade.mode==1,a->u.fade.duration,a->u.fade.rgba);
    case MARVEL_COOKED_CUT_SET_ALPHA:
        return c&&o->set_alpha(o->ctx,q->caster,a->u.alpha);
    case MARVEL_COOKED_CUT_ALPHA_FADE:
        q->timer=0.f;
        return c&&o->set_alpha(o->ctx,q->caster,a->u.fade.mode==1?1.f:0.f);
    case MARVEL_COOKED_CUT_COLOR_FADE:
        q->timer=0.f;
        if(!view(o,q->caster,&v)) return false;
        if(v.animator) memcpy(q->start_rgba,v.anim_rgba,sizeof q->start_rgba);
        return true;
    case MARVEL_COOKED_CUT_SET_ANIM_COLOR: {
        if(!view(o,q->caster,&v)) return false;
        if(!v.animator) return true;
        uint8_t rgba[4];
        for(size_t i=0;i<3;++i) rgba[i]=channel(((float)a->u.rgba[i]/255.f)*255.f);
        rgba[3]=channel(v.alpha*255.f);
        return o->set_anim_rgba(o->ctx,v.animator,rgba);
    }
    default:return false;
    }
}

bool marvel_ny_cut_action_start(MarvelNYCutProgram *p,const MarvelNYCutOps *o,size_t i,bool scene)
{
    if(!p||!p->initialized||p->failed||!valid_ops(o)||i>=p->action_count) return false;
    return do_start(p,o,i,scene)||fail(p);
}

bool marvel_ny_cut_action_done(const MarvelNYCutProgram *p,const MarvelNYCutOps *o,size_t i,bool *done)
{
    if(!p||!p->initialized||p->failed||!o||!done||i>=p->action_count) return false;
    const MarvelNYCutAction *q=p->actions+i;
    const MarvelCookedCutsceneAction *a=&q->authored;
    MarvelNYCutView v;
    bool active;
    *done=true;
    switch(a->kind) {
    case MARVEL_COOKED_CUT_WAIT: *done=q->timer>=a->u.duration;return true;
    case MARVEL_COOKED_CUT_TRANSLATE: *done=q->timer>=a->u.translation.duration;return true;
    case MARVEL_COOKED_CUT_FOLLOW_PATH: *done=q->timer>=a->u.path.duration;return true;
    case MARVEL_COOKED_CUT_ALPHA_FADE:
    case MARVEL_COOKED_CUT_COLOR_FADE: *done=q->timer>=a->u.fade.duration;return true;
    case MARVEL_COOKED_CUT_SCREEN_FADE:
        if(!o->screen_is_fading(o->ctx,p->owner,&active)) return false;
        *done=!active;return true;
    case MARVEL_COOKED_CUT_PLAY_SFX:
        if(!q->started) {*done=false;return true;}
        if(!o->sound_playing(o->ctx,a->u.sound,&active)) return false;
        *done=!active;return true;
    case MARVEL_COOKED_CUT_PLAY_MUSIC:
        if(!q->started) {*done=false;return true;}
        if(!o->music_playing(o->ctx,&active)) return false;
        *done=!active;return true;
    case MARVEL_COOKED_CUT_PLAY_ANIMATION: {
        if(!view(o,q->caster,&v)) return false;
        const MarvelCookedGuid gid=a->u.animation.animation_cast;
        const MarvelNYCutCast *c=lookup(p,gid);
        if(c&&c->authored.kind!=MARVEL_COOKED_CAST_ANIMATION&&(!v.actor||!v.active)) return true;
        if((q->caster&&!v.can_do)||!v.animator) return true;
        *done=v.animation_finished&&(a->u.animation.loop<=0||q->animation_loops>=a->u.animation.loop);
        return true;
    }
    default:return true; /* only prepare source-closed variants */
    }
}

static bool curve_position(const MarvelNYCutOps *o,MarvelStage01Id cast,MarvelStage01Id curve,float ratio)
{
    MarvelNYCutCurve c;
    if(!o->sample_curve(o->ctx,curve,ratio,&c)) return false;
    const float lateral=(c.evaluated_y-.5f)*2.f;
    const float scale=c.end_offset*.25f;
    const float xyz[3]={c.position[0]+c.end_offset*ratio,
                       c.position[1]+(c.path_in_z?0.f:-lateral*scale),
                       c.position[2]+(c.path_in_z?lateral*scale:0.f)};
    return o->set_position(o->ctx,cast,xyz);
}
static bool do_end(MarvelNYCutProgram *p,const MarvelNYCutOps *o,size_t i)
{
    MarvelNYCutAction *q=p->actions+i;
    const MarvelCookedCutsceneAction *a=&q->authored;
    MarvelNYCutView v;
    q->started=false;
    switch(a->kind) {
    case MARVEL_COOKED_CUT_TRANSLATE:
        return !q->caster||(view(o,q->caster,&v)&&(!v.can_do||o->set_position(o->ctx,q->caster,q->target)));
    case MARVEL_COOKED_CUT_FOLLOW_PATH:
        return !q->caster||(view(o,q->caster,&v)&&(!v.can_do||!q->path||curve_position(o,q->caster,q->path,1.f)));
    case MARVEL_COOKED_CUT_ALPHA_FADE:
        return o->set_alpha(o->ctx,q->caster,a->u.fade.mode==1?0.f:1.f);
    case MARVEL_COOKED_CUT_SCREEN_FADE:
        return o->screen_fade(o->ctx,p->owner,a->u.fade.mode==1,0.f,a->u.fade.rgba);
    case MARVEL_COOKED_CUT_COLOR_FADE: {
        if(!view(o,q->caster,&v)) return false;
        if(!v.animator) return true;
        uint8_t rgba[4];
        for(size_t k=0;k<3;++k) rgba[k]=channel(((float)a->u.fade.rgba[k]/255.f)*255.f);
        rgba[3]=channel(v.alpha*255.f);
        return o->set_anim_rgba(o->ctx,v.animator,rgba);
    }
    default: return true;
    }
}

static bool do_tick(MarvelNYCutProgram *p,const MarvelNYCutOps *o,size_t i,float dt)
{
    MarvelNYCutAction *q=p->actions+i;
    const MarvelCookedCutsceneAction *a=&q->authored;
    MarvelNYCutView v;
    bool done;
    if(!q->started) return true;
    switch(a->kind) {
    case MARVEL_COOKED_CUT_WAIT: q->timer+=dt;break;
    case MARVEL_COOKED_CUT_TRANSLATE: {
        q->timer+=dt;
        if(!view(o,q->caster,&v)) return false;
        if(q->caster&&v.can_do) {
            const float ratio=q->timer/a->u.translation.duration;
            const float t=ease_value(a->u.translation.ease_direction,a->u.translation.ease_type,(double)ratio);
            float xyz[3];
            for(size_t k=0;k<3;++k) xyz[k]=(float)(((double)q->target[k]-(double)q->start[k])*(double)t+(double)q->start[k]);
            if(!o->set_position(o->ctx,q->caster,xyz)) return false;
        }
        break;
    }
    case MARVEL_COOKED_CUT_FOLLOW_PATH: {
        q->timer+=dt;
        if(!view(o,q->caster,&v)) return false;
        if(q->caster&&v.can_do&&q->path) {
            const float f=q->timer/a->u.path.duration;
            const double bounded=f<0.f?0.:f>1.f?1.:(double)f;
            const float t=ease_value(a->u.path.ease_direction,a->u.path.ease_type,bounded);
            if(!curve_position(o,q->caster,q->path,t)) return false;
        }
        break;
    }
    case MARVEL_COOKED_CUT_ALPHA_FADE: {
        q->timer+=dt;
        const float ratio=q->timer/a->u.fade.duration;
        if(!o->set_alpha(o->ctx,q->caster,a->u.fade.mode==1?1.f-ratio:ratio)) return false;
        break;
    }
    case MARVEL_COOKED_CUT_COLOR_FADE: {
        if(!view(o,q->caster,&v)) return false;
        if(v.animator) {
            const float f=q->timer/a->u.fade.duration;
            uint8_t rgba[4];
            for(size_t k=0;k<3;++k) {
                const double from=(double)q->start_rgba[k],to=(double)a->u.fade.rgba[k];
                rgba[k]=channel((float)((to-from)*(double)f+from));
            }
            rgba[3]=channel(v.alpha*255.f);
            if(!o->set_anim_rgba(o->ctx,v.animator,rgba)) return false;
        }
        q->timer+=dt;
        break;
    }
    case MARVEL_COOKED_CUT_PLAY_ANIMATION:
        if(!view(o,q->caster,&v)) return false;
        if(v.animator&&v.animation_finished&&a->u.animation.loop>0&&q->animation_loops<a->u.animation.loop) {
            ++q->animation_loops;
            if(!o->animator_replay(o->ctx,v.animator)) return false;
        }
        break;
    default:break;
    }
    if(!marvel_ny_cut_action_done(p,o,i,&done)) return false;
    return !done||do_end(p,o,i);
}

bool marvel_ny_cut_action_tick(MarvelNYCutProgram *p,const MarvelNYCutOps *o,size_t i,float dt)
{
    if(!p||!p->initialized||p->failed||!valid_ops(o)||i>=p->action_count||!isfinite(dt)||dt<0.f) return false;
    return do_tick(p,o,i,dt)||fail(p);
}

bool marvel_ny_cut_play_looping_sounds(const MarvelNYCutProgram *p,const MarvelNYCutOps *o)
{
    if(!p||!p->initialized||p->failed||!o||!o->loop_sound_request) return false;
    for(size_t i=0;i<p->action_count;++i)
        if(p->actions[i].loop_sound&&!o->loop_sound_request(o->ctx,p->actions[i].sound_index)) return false;
    return true;
}
static bool next(MarvelNYCutProgram *p,const MarvelNYCutOps *o,bool scene)
{
    while(p->cursor<p->action_count) {
        const size_t i=p->cursor++;
        if(!do_start(p,o,i,scene)) return false;
        if(p->actions[i].authored.blocking) return true;
    }
    return marvel_ny_cut_program_stop(p,o,true);
}
bool marvel_ny_cut_program_begin(MarvelNYCutProgram *p,const MarvelNYCutOps *o,bool wait,
                                 bool lock,bool scene)
{
    if(!p||!p->initialized||p->failed||p->begun||!valid_ops(o)||!o->start_effects_after_resolve) return false;
    p->waiting=wait;
    p->can_send_lock=lock;
    for(size_t i=0;i<p->cast_count;++i) {
        const MarvelNYCutCast *c=p->casts+i;
        if(c->authored.kind==MARVEL_COOKED_CAST_PLAYER) {
            MarvelStage01Id seat=0,actor=0;
            if(!o->resolve_player(o->ctx,c->instance,c->authored.player_id,&seat,&actor)) return fail(p);
        }
    }
    if(!o->start_effects_after_resolve(o->ctx,p->owner)) return fail(p);
    p->begun=true;
    return next(p,o,scene)||fail(p);
}

bool marvel_ny_cut_program_tick(MarvelNYCutProgram *p,const MarvelNYCutOps *o,float dt,
                                bool paused,bool scene,bool ready)
{
    bool done;
    if(!p||!p->initialized||p->failed||!valid_ops(o)||!isfinite(dt)||dt<0.f) return false;
    if(!p->begun||p->exhausted||paused) return true;
    if(p->waiting&&scene&&p->can_send_lock&&!ready) return true;
    p->waiting=false;
    for(size_t i=0;i<p->cast_count;++i)
        if(!o->cast_tick(o->ctx,p->casts[i].instance,dt)) return fail(p);
    for(size_t i=0;i<p->cursor;++i)
        if(!do_tick(p,o,i,dt)) return fail(p);
    for(size_t i=0;i<p->cast_count;++i)
        if(!o->cast_post(o->ctx,p->casts[i].instance)) return fail(p);
    if(!marvel_ny_cut_play_looping_sounds(p,o)||!p->cursor||
       !marvel_ny_cut_action_done(p,o,p->cursor-1,&done)) return fail(p);
    return !done||next(p,o,scene)||fail(p);
}

enum { FADE_CLEAR=0, FADE_COVERED=1, FADE_REVEALING=2, FADE_COVERING=3 };
static void set_fade(MarvelNYCutFadeFX *f,uint8_t state) {f->state=state;f->state_changed=true;}
void marvel_ny_cut_fade_reset(MarvelNYCutFadeFX *f)
{
    if(f) *f=(MarvelNYCutFadeFX){.rgba={0,0,0,255}};
}
bool marvel_ny_cut_fade_request(MarvelNYCutFadeFX *f,bool start,float seconds,const uint8_t rgba[4])
{
    if(!f||!rgba||!isfinite(seconds)) return false;
    if(seconds>0.f) {
        f->duration=seconds;
        f->timer=seconds;
        set_fade(f,start?FADE_COVERING:FADE_REVEALING);
    } else set_fade(f,start?FADE_COVERED:FADE_CLEAR);
    memcpy(f->rgba,rgba,4);
    return true;
}
bool marvel_ny_cut_fade_tick(MarvelNYCutFadeFX *f,float dt)
{
    if(!f||!isfinite(dt)||dt<0.f) return false;
    f->state_changed=false;
    if(f->state==FADE_REVEALING||f->state==FADE_COVERING) {
        f->timer-=dt;
        if(f->timer<=0.f) set_fade(f,f->state==FADE_REVEALING?FADE_CLEAR:FADE_COVERED);
    }
    return true;
}
bool marvel_ny_cut_fade_is_fading(const MarvelNYCutFadeFX *f)
{
    return f&&f->state!=FADE_CLEAR&&f->state!=FADE_COVERED;
}
float marvel_ny_cut_fade_intensity(const MarvelNYCutFadeFX *f)
{
    if(!f) return 0.f;
    if(f->force_intensity) return f->forced_intensity;
    if(f->state==FADE_COVERED) return 1.f;
    if(f->state!=FADE_REVEALING&&f->state!=FADE_COVERING) return 0.f;
    float t=f->duration==0.f?0.f:f->timer/f->duration;
    if(t<0.f) t=0.f;
    if(t>1.f) t=1.f;
    return f->state==FADE_REVEALING?t:1.f-t;
}

bool marvel_ny_cut_evaluate_curve(const MarvelNYCutCurveKey *keys,size_t n,int32_t pre,
                                  int32_t post,float input,float *value)
{
    if(!value||!isfinite(input)||(n&&!keys)) return false;
    if(!n) {*value=0.f;return true;}
    if(n==1) {*value=keys[0].value;return true;}
    if(input<keys[0].position) {
        if(pre!=0) return false;
        *value=keys[0].value;return true;
    }
    if(input>keys[n-1].position) {
        if(post!=0) return false;
        *value=keys[n-1].value;return true;
    }
    for(size_t i=1;i<n;++i) {
        const MarvelNYCutCurveKey *a=keys+i-1,*b=keys+i;
        if(input>b->position) continue;
        if(a->continuity==1) {
            /* Stock Step compares raw input with 1, not the segment fraction. */
            *value=input<1.f?a->value:b->value;return true;
        }
        if(a->continuity!=0||b->position<=a->position) return false;
        const float t=(input-a->position)/(b->position-a->position);
        const float square=t*t,cube=square*t;
        float y=((2.f*cube-3.f*square)+1.f)*a->value;
        y+=((cube-2.f*square)+t)*a->tangent_out;
        y+=(3.f*square-2.f*cube)*b->value;
        y+=(cube-square)*b->tangent_in;
        *value=y;return true;
    }
    return false;
}
