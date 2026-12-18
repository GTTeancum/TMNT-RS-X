#include "cooked_intro_position_bind.h"
#include <math.h>
#include <string.h>

static bool same(const char *x,const char *y) {return x&&y&&strcmp(x,y)==0;}
static bool same_bytes(MarvelCookedBytes a,MarvelCookedBytes b)
{return a.data&&b.data&&a.size==b.size&&memcmp(a.data,b.data,a.size)==0;}
static bool same_guid(MarvelCookedGuid a,MarvelCookedGuid b)
{
    bool nonempty=false;
    for(size_t i=0;i<sizeof a.identity;++i) if(a.identity[i]) nonempty=true;
    return nonempty&&!memcmp(a.identity,b.identity,sizeof a.identity);
}
static bool vec(const float xyz[3])
{return xyz&&isfinite(xyz[0])&&isfinite(xyz[1])&&isfinite(xyz[2]);}

static const MarvelCookedRoleField *take(const MarvelCookedRoleField **p,const MarvelCookedRoleField *end,
        const char *owner,const char *name,MarvelCookedRoleValueKind kind,size_t depth)
{
    if(*p==end) return NULL;
    const MarvelCookedRoleField *f=(*p)++;
    if(!same(f->owner,owner)||!same(f->name,name)||f->kind!=kind||f->depth!=depth) return NULL;
    if(depth&&!same(f->list[0],"Curve")) return NULL;
    if(depth&&f->index[0]!=0) return NULL;
    if(depth==2&&!same(f->list[1],"Keys")) return NULL;
    return f;
}
static const MarvelCookedRoleField *root_curve(const MarvelCookedRoleField **p,const MarvelCookedRoleField *end,
        const char *name,MarvelCookedRoleValueKind kind)
{return take(p,end,"CurveObject",name,kind,0);}
static const MarvelCookedRoleField *curve(const MarvelCookedRoleField **p,const MarvelCookedRoleField *end,
        const char *name,MarvelCookedRoleValueKind kind)
{return take(p,end,"ParisCurve",name,kind,1);}
static bool flt(const MarvelCookedRoleField *f,float *v)
{
    if(!f||f->width!=1||!isfinite(f->value.floatv[0])) return false;
    *v=f->value.floatv[0];
    return true;
}
static bool integer(const MarvelCookedRoleField *f,int32_t *v)
{
    if(!f||f->width!=1) return false;
    *v=f->value.intv[0];
    return true;
}
static bool key_field(const MarvelCookedRoleField **p,const MarvelCookedRoleField *end,
                      size_t i,const char *name,MarvelCookedRoleValueKind kind,float *f,int32_t *v)
{
    const MarvelCookedRoleField *field=take(p,end,"ParisCurveKey",name,kind,2);
    if(!field||field->index[1]!=i) return false;
    return kind==MARVEL_ROLE_F32?flt(field,f):integer(field,v);
}
bool marvel_ny_intro_curve_decode(const MarvelStage01TypedCatalog *c,const MarvelStage01TypedActor *a,
                                  MarvelNYIntroCurveDef *out)
{
    if(!c||!a||!out||a->is_texture||a->type!=MARVEL_COOKED_STAGE_CURVE||!c->fields||
       !c->objects||c->staged||a->first_field>c->field_count||a->field_count>c->field_count-a->first_field||
       !marvel_cooked_string_equals(a->common.reader_name,"ParisSerializer.CurveObjectReadWriter"))
        return false;
    bool published=false;
    for(size_t i=0;i<c->object_count;++i) if(c->objects+i==a) published=true;
    if(!published) return false;
    const MarvelCookedRoleField *p=c->fields+a->first_field,*end=p+a->field_count;
    const MarvelCookedRoleField *f=root_curve(&p,end,"Curve",MARVEL_ROLE_NESTED_OBJECT);
    if(!f||!marvel_cooked_string_equals(f->wire_type,"ParisSerializer.ParisCurveReadWriter")) return false;
    f=curve(&p,end,"Keys",MARVEL_ROLE_LIST_COUNT);
    if(!f||f->value.count!=2) return false;
    MarvelNYIntroCurveDef d={.source_guid=a->common.id};
    for(size_t i=0;i<2;++i) {
        MarvelNYCutCurveKey *k=d.keys+i;
        if(!key_field(&p,end,i,"Continuity",MARVEL_ROLE_I32,NULL,&k->continuity)||k->continuity!=0||
           !key_field(&p,end,i,"Position",MARVEL_ROLE_F32,&k->position,NULL)||
           !key_field(&p,end,i,"TangentIn",MARVEL_ROLE_F32,&k->tangent_in,NULL)||
           !key_field(&p,end,i,"TangentOut",MARVEL_ROLE_F32,&k->tangent_out,NULL)||
           !key_field(&p,end,i,"Value",MARVEL_ROLE_F32,&k->value,NULL))
            return false;
    }
    if(d.keys[0].position!=0.f||d.keys[1].position!=1.f||
       !flt(curve(&p,end,"MaxY",MARVEL_ROLE_F32),&d.max_y)||
       !flt(curve(&p,end,"MinY",MARVEL_ROLE_F32),&d.min_y)||
       !integer(curve(&p,end,"PostLoop",MARVEL_ROLE_I32),&d.post_loop)||
       !integer(curve(&p,end,"PreLoop",MARVEL_ROLE_I32),&d.pre_loop)||d.pre_loop!=0||d.post_loop!=0||
       !flt(root_curve(&p,end,"EndOffset",MARVEL_ROLE_F32),&d.end_offset)) return false;
    f=root_curve(&p,end,"PathInZ",MARVEL_ROLE_BOOL);
    if(!f||f->width!=1||!f->value.flag||p!=end) return false;
    d.path_in_z=f->value.flag;
    *out=d;
    return true;
}

bool marvel_ny_intro_basic_cast_prepare(MarvelNYIntroBasicCast *out,MarvelStage01Id owner,
                                      MarvelStage01Id instance,const MarvelCookedCutsceneCast *a)
{
    if(!out||!a||!owner||!instance||!vec(a->position)||!vec(a->start_position)||
       (a->kind!=MARVEL_COOKED_CAST_GAME_OBJECT&&a->kind!=MARVEL_COOKED_CAST_PLAYER))
        return false;
    MarvelNYIntroBasicCast s={.owner=owner,.instance=instance,.authored=*a,.ready=true};
    memcpy(s.position,a->position,sizeof s.position);
    memcpy(s.start_position,a->start_position,sizeof s.start_position);
    s.animation_set=a->animation_set;
    s.start_animation=a->start_animation;
    s.texture_path=a->texture_path;
    s.horizontal_flipped=a->horizontal_flipped;
    s.start_horizontal_flipped=a->start_horizontal_flipped;
    *out=s;
    return true;
}

static bool find_scene(const MarvelNYIntroBasicCast *s,const MarvelNYIntroRefOps *o,MarvelStage01Id *active)
{
    bool preview=false;
    if(!s||!s->ready||!o||!o->use_preview||!o->active_scene||
       !o->use_preview(o->ctx,s->instance,&preview)||preview) return false;
    return o->active_scene(o->ctx,active);
}
static bool named(const MarvelNYIntroRefOps *o,MarvelStage01Id scene,MarvelCookedBytes name,MarvelStage01Id *out)
{
    size_t n=0;
    *out=0;
    if(!scene||!name.size) return true;
    if(!o->scene_object_count||!o->scene_object_at||!o->scene_object_count(o->ctx,scene,&n)) return false;
    for(size_t i=0;i<n;++i) {
        MarvelStage01Id id;
        MarvelCookedBytes obj_name;
        if(!o->scene_object_at(o->ctx,scene,i,&id,&obj_name)||!id) return false;
        if(same_bytes(obj_name,name)) {
            *out=id;
            return true;
        }
    }
    return true;
}
static bool player_info(const MarvelNYIntroRefOps *o,uint8_t wanted,MarvelStage01Id *out)
{
    size_t n=0;
    *out=0;
    if(!o->player_count||!o->player_at||!o->player_count(o->ctx,&n)) return false;
    for(size_t i=0;i<n;++i) {
        uint8_t id;
        MarvelStage01Id seat;
        if(!o->player_at(o->ctx,i,&seat,&id)||!seat) return false;
        if(id==wanted) {
            *out=seat;
            return true;
        }
    }
    return true;
}
static bool player_object(const MarvelNYIntroBasicCast *s,const MarvelNYIntroRefOps *o,
                          MarvelStage01Id scene,MarvelStage01Id *seat,MarvelStage01Id *actor)
{
    *seat=0;*actor=0;
    if(!scene) return true;
    return player_info(o,s->authored.player_id,seat)&&
           (!*seat||(o->scene_current_player&&o->scene_current_player(o->ctx,scene,*seat,actor)));
}
static bool named_role(MarvelCookedStageType type)
{
    switch(type) {
    case MARVEL_COOKED_STAGE_CUTSCENE_NODE:case MARVEL_COOKED_STAGE_PLAYER_SPAWN_POINT:
    case MARVEL_COOKED_STAGE_BEATEMUP_CAMERA:case MARVEL_COOKED_STAGE_BASIC_SHADOW:
    case MARVEL_COOKED_STAGE_CURVE:return true;
    default:return false;
    }
}
static void detach(MarvelNYIntroBasicCast *s)
{
    /* Base native SetGameObject(null) clears links/cache resources, not the
     * position, start position, flip, or animation/texture path strings. */
    s->actor=0;s->animator=0;s->body=0;
}
static bool obtain_object(const MarvelNYIntroRefOps *o,MarvelStage01Id id,MarvelNYIntroObjectState *v)
{
    *v=(MarvelNYIntroObjectState){0};
    return o->read_object&&o->read_object(o->ctx,id,v)&&v->actor==id&&vec(v->position);
}
bool marvel_ny_intro_install_curve(const MarvelStage01TypedCatalog *catalog,const MarvelStage01TypedActor *source,
                                  const MarvelNYIntroRefOps *o,MarvelStage01Id actor,MarvelNYIntroBoundCurve *out)
{
    MarvelNYIntroCurveDef d;
    MarvelNYIntroObjectState v;
    if(!out||!o||!o->install_curve||!actor||
       !marvel_ny_intro_curve_decode(catalog,source,&d)||
       !obtain_object(o,actor,&v)||v.type!=MARVEL_COOKED_STAGE_CURVE||
       !same_guid(v.source_guid,d.source_guid))
        return false;
    *out=(MarvelNYIntroBoundCurve){.actor=actor,.definition=d};
    if(!o->install_curve(o->ctx,actor,&out->definition)) return false;
    out->installed=true;
    return true;
}

static bool bind(MarvelNYIntroBasicCast *s,const MarvelNYIntroRefOps *o,MarvelStage01Id actor)
{
    MarvelNYIntroObjectState v;
    detach(s);
    if(!actor) return true;
    if(!obtain_object(o,actor,&v)) return false;
    if(s->authored.kind==MARVEL_COOKED_CAST_PLAYER?!v.is_player:!named_role(v.type)) return false;
    if(v.texture_path.size) return false; /* no TextureGameObject cast on this owned path */
    s->actor=actor;s->animator=v.animator;s->body=v.body;
    s->animation_set=v.animation_set;
    s->start_animation=v.current_animation;
    s->texture_path=v.texture_path;
    s->horizontal_flipped=v.horizontal_flipped;
    s->start_horizontal_flipped=v.horizontal_flipped;
    /* Stock SetGameObject writes both caches from actual actor Position. */
    memcpy(s->position,v.position,sizeof s->position);
    memcpy(s->start_position,v.position,sizeof s->start_position);
    return true;
}

bool marvel_ny_intro_basic_cast_reset(MarvelNYIntroBasicCast *s,const MarvelNYIntroRefOps *o)
{
    MarvelStage01Id active=0,actor=0,seat=0;
    if(!find_scene(s,o,&active)) return false;
    MarvelNYIntroBasicCast t=*s;
    memcpy(t.position,t.start_position,sizeof t.position);
    t.horizontal_flipped=t.start_horizontal_flipped;
    detach(&t);
    if(t.authored.kind==MARVEL_COOKED_CAST_GAME_OBJECT) {
        if(!named(o,active,t.authored.game_object_name,&actor)||!actor) return false;
    } else if(!player_object(&t,o,active,&seat,&actor)) return false;
    if(!bind(&t,o,actor)) return false;
    /* In the owned empty-guest slot this branch creates no animator.
     * Fail if an unrelated/removed actor needs preview assets. */
    if(!actor&&(t.animation_set.size||t.texture_path.size)) return false;
    t.reset_bound=true;
    *s=t;
    return true;
}
bool marvel_ny_intro_basic_cast_resolve_player(MarvelNYIntroBasicCast *s,const MarvelNYIntroRefOps *o,
                                              MarvelStage01Id *seat,MarvelStage01Id *actor)
{
    MarvelStage01Id active=0,info=0,found=0;
    if(!s||s->authored.kind!=MARVEL_COOKED_CAST_PLAYER||!seat||!actor||!find_scene(s,o,&active)||
       !player_object(s,o,active,&info,&found)) return false;
    MarvelNYIntroBasicCast t=*s;
    if(!bind(&t,o,found)) return false;
    *s=t;*seat=info;*actor=found;
    return true;
}
bool marvel_ny_intro_basic_cast_position(const MarvelNYIntroBasicCast *s,float xyz[3])
{
    if(!s||!s->ready||!xyz) return false;
    memcpy(xyz,s->position,sizeof s->position);
    return true;
}
bool marvel_ny_intro_basic_cast_set_position(MarvelNYIntroBasicCast *s,const MarvelNYIntroRefOps *o,
                                            const float xyz[3])
{
    MarvelStage01Id scene=0;
    if(!s||!s->ready||!o||!o->notify_cast_position||!vec(xyz)) return false;
    if(s->actor) {
        if(!o->owner_scene||!o->owner_scene(o->ctx,s->owner,&scene)) return false;
        if(scene&&(!o->set_object_position||!o->set_object_position(o->ctx,s->actor,xyz))) return false;
    }
    /* Cache requested coordinate even if native virtual setter clamps the
     * actual camera; capture again only on source bind/ResolvePlayer. */
    memcpy(s->position,xyz,sizeof s->position);
    if(!o->notify_cast_position(o->ctx,s->instance)) return false;
    return !s->body||(o->reset_body_prediction&&o->reset_body_prediction(o->ctx,s->body));
}
bool marvel_ny_intro_basic_cast_curve(const MarvelNYIntroBasicCast *s,const MarvelNYIntroRefOps *o,MarvelStage01Id *out)
{
    MarvelNYIntroObjectState v;
    if(!s||!s->ready||!o||!out) return false;
    if(!s->actor) {*out=0;return true;}
    if(!obtain_object(o,s->actor,&v)||v.type!=MARVEL_COOKED_STAGE_CURVE) return false;
    *out=s->actor;
    return true;
}

bool marvel_ny_intro_sample_curve(const MarvelNYIntroRefOps *o,MarvelStage01Id actor,float ratio,
                                MarvelNYCutCurve *out)
{
    MarvelNYIntroLiveCurve c;
    MarvelNYIntroObjectState actor_view;
    MarvelNYCutCurve result={0};
    if(!o||!o->read_curve||!actor||!out||!isfinite(ratio)||ratio<0.f||ratio>1.f||
       !obtain_object(o,actor,&actor_view)||actor_view.type!=MARVEL_COOKED_STAGE_CURVE||
       !o->read_curve(o->ctx,actor,&c)||!c.curve||!c.path_in_z||!vec(c.position)||!isfinite(c.end_offset)||
       !same_guid(actor_view.source_guid,c.curve->source_guid))
        return false;
    const MarvelNYIntroCurveDef *d=c.curve;
    if(!d->path_in_z||d->pre_loop!=0||d->post_loop!=0||d->keys[0].continuity!=0||d->keys[1].continuity!=0||
       d->keys[0].position!=0.f||d->keys[1].position!=1.f||
       !marvel_ny_cut_evaluate_curve(d->keys,2,d->pre_loop,d->post_loop,ratio,&result.evaluated_y)||
       !isfinite(result.evaluated_y))
        return false;
    memcpy(result.position,c.position,sizeof result.position);
    result.end_offset=c.end_offset;
    result.path_in_z=c.path_in_z;
    *out=result;
    return true;
}
