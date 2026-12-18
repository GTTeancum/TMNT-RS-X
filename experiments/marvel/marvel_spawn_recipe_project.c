#include "marvel_spawn_recipe_project.h"

#include <string.h>

typedef struct RecipeProjection {
    const MarvelExtRecipeBuffers *b;
    MarvelExtIntern intern;
    void *ctx;
    MarvelExtRecipeProjectStatus status;
    MarvelExtRecipeProjectIssue issue;
    size_t recipes,actions,steps,first,count,color_first,color_count;
    bool open,finished;
} RecipeProjection;

static bool reject(RecipeProjection *p,MarvelExtRecipeProjectStatus s)
{
    p->status=s;
    return false;
}
static MarvelExtId key(MarvelCookedGuid g)
{
    MarvelExtId r;
    memcpy(r.bytes,g.identity,sizeof r.bytes);
    return r;
}
static MarvelExtAttackRef attack_ref(const MarvelCookedGuid a[2])
{
    return (MarvelExtAttackRef){key(a[0]),key(a[1])};
}
static void bits(MarvelExtF32 *dst,const float *src,size_t n)
{
    memcpy(dst,src,n*sizeof *dst);
}
static bool string_ref(RecipeProjection *p,MarvelCookedBytes in,MarvelExtText *out)
{
    if(!in.size) {
        *out=(MarvelExtText){0};
        return true;
    }
    return (in.data&&in.size<=UINT32_MAX&&p->intern(p->ctx,in.data,in.size,out)&&
            out->length==in.size&&out->length<=UINT32_MAX-out->offset)||
           reject(p,MARVEL_EXT_RECIPE_TEXT_REJECTED);
}
static uint32_t opcode(MarvelCookedSpawnActionType kind)
{
    switch(kind) {
    case MARVEL_COOKED_SPAWN_TRIGGER: return MARVEL_EXT_SPAWN_TRIGGER;
    case MARVEL_COOKED_SPAWN_PRIORITY: return MARVEL_EXT_SPAWN_PRIORITY;
    case MARVEL_COOKED_SPAWN_DISABLE_PHYSICS: return MARVEL_EXT_SPAWN_DISABLE_PHYSICS;
    case MARVEL_COOKED_SPAWN_ENABLE_PHYSICS: return MARVEL_EXT_SPAWN_ENABLE_PHYSICS;
    case MARVEL_COOKED_SPAWN_INVULNERABILITY: return MARVEL_EXT_SPAWN_INVULNERABILITY;
    case MARVEL_COOKED_SPAWN_SET_POSITION: return MARVEL_EXT_SPAWN_SET_POSITION;
    case MARVEL_COOKED_SPAWN_RANDOM_FRAME: return MARVEL_EXT_SPAWN_RANDOM_FRAME;
    case MARVEL_COOKED_SPAWN_DROP: return MARVEL_EXT_SPAWN_DROP;
    case MARVEL_COOKED_SPAWN_ATTACK: return MARVEL_EXT_SPAWN_ATTACK;
    case MARVEL_COOKED_SPAWN_PLAY_ANIMATION: return MARVEL_EXT_SPAWN_PLAY_ANIMATION;
    case MARVEL_COOKED_SPAWN_PLAY_CUSTOM_ANIMATION: return MARVEL_EXT_SPAWN_PLAY_CUSTOM_ANIMATION;
    case MARVEL_COOKED_SPAWN_ANIMATION_SPEED: return MARVEL_EXT_SPAWN_ANIMATION_SPEED;
    case MARVEL_COOKED_SPAWN_PAUSE_ANIMATION: return MARVEL_EXT_SPAWN_PAUSE_ANIMATION;
    case MARVEL_COOKED_SPAWN_RESUME_ANIMATION: return MARVEL_EXT_SPAWN_RESUME_ANIMATION;
    case MARVEL_COOKED_SPAWN_WAIT_TIME: return MARVEL_EXT_SPAWN_WAIT_TIME;
    case MARVEL_COOKED_SPAWN_WAIT_ANIMATION: return MARVEL_EXT_SPAWN_WAIT_ANIMATION;
    case MARVEL_COOKED_SPAWN_VISIBILITY: return MARVEL_EXT_SPAWN_VISIBILITY;
    case MARVEL_COOKED_SPAWN_SHADOW_VISIBILITY: return MARVEL_EXT_SPAWN_SHADOW_VISIBILITY;
    case MARVEL_COOKED_SPAWN_FACE_PLAYERS: return MARVEL_EXT_SPAWN_FACE_PLAYERS;
    case MARVEL_COOKED_SPAWN_JUMP: return MARVEL_EXT_SPAWN_JUMP;
    case MARVEL_COOKED_SPAWN_WAIT_JUMP: return MARVEL_EXT_SPAWN_WAIT_JUMP;
    case MARVEL_COOKED_SPAWN_RUNIN: return MARVEL_EXT_SPAWN_RUNIN;
    case MARVEL_COOKED_SPAWN_SHAKE: return MARVEL_EXT_SPAWN_SHAKE;
    case MARVEL_COOKED_SPAWN_COLOR_SHIFT: return MARVEL_EXT_SPAWN_COLOR_SHIFT;
    case MARVEL_COOKED_SPAWN_DROP_ATTACK_ANTIC: return MARVEL_EXT_SPAWN_DROP_ATTACK_ANTIC;
    case MARVEL_COOKED_SPAWN_DROP_ATTACK: return MARVEL_EXT_SPAWN_DROP_ATTACK;
    }
    return 0;
}
static bool action_fields(RecipeProjection *p,const MarvelCookedSpawnAction *a,MarvelExtSpawnAction *v)
{
#define COPY(vfield,afield) bits(&v->u.vfield,&a->u.afield,1)
#define FIELD(f) COPY(f,f)
#define ARRAY(vfield,afield,n) bits(v->u.vfield,a->u.afield,n)
#define VALUE(vfield,afield) (v->u.vfield=a->u.afield)
#define FLAG(f) VALUE(f,f)
    v->kind=opcode(a->kind);
    switch(v->kind) {
    case MARVEL_EXT_SPAWN_TRIGGER: case MARVEL_EXT_SPAWN_DISABLE_PHYSICS:
    case MARVEL_EXT_SPAWN_ENABLE_PHYSICS: case MARVEL_EXT_SPAWN_RANDOM_FRAME:
    case MARVEL_EXT_SPAWN_DROP: case MARVEL_EXT_SPAWN_PLAY_CUSTOM_ANIMATION:
    case MARVEL_EXT_SPAWN_PAUSE_ANIMATION: case MARVEL_EXT_SPAWN_RESUME_ANIMATION:
    case MARVEL_EXT_SPAWN_WAIT_ANIMATION: case MARVEL_EXT_SPAWN_FACE_PLAYERS:
    case MARVEL_EXT_SPAWN_WAIT_JUMP: break;
    case MARVEL_EXT_SPAWN_PRIORITY:
        return string_ref(p,a->u.text,&v->u.render_priority);
    case MARVEL_EXT_SPAWN_PLAY_ANIMATION:
        return string_ref(p,a->u.text,&v->u.animation);
    case MARVEL_EXT_SPAWN_INVULNERABILITY: COPY(invulnerability,number); break;
    case MARVEL_EXT_SPAWN_ANIMATION_SPEED: COPY(animation_speed,number); break;
    case MARVEL_EXT_SPAWN_WAIT_TIME: COPY(wait_time,number); break;
    case MARVEL_EXT_SPAWN_SET_POSITION: ARRAY(position,offset,3); break;
    case MARVEL_EXT_SPAWN_ATTACK:
        FIELD(attack.additional_offset); ARRAY(attack.offset,attack.offset,3);
        FLAG(attack.align_with_target); VALUE(attack.position_mode,attack.position_mode); break;
    case MARVEL_EXT_SPAWN_VISIBILITY:
        FLAG(visibility.apply_to_shadow); FLAG(visibility.visible); break;
    case MARVEL_EXT_SPAWN_SHADOW_VISIBILITY: VALUE(shadow_visible,flag); break;
    case MARVEL_EXT_SPAWN_JUMP:
        FIELD(jump.horizontal); FIELD(jump.vertical); FIELD(jump.speed); FLAG(jump.end_at_peak); break;
    case MARVEL_EXT_SPAWN_RUNIN:
        FLAG(run.fly_in_from_top); FLAG(run.force_walk_speed); FLAG(run.is_fly_in);
        FLAG(run.is_landing); FLAG(run.is_walk); FIELD(run.gravity_acceleration);
        FIELD(run.gravity_max_speed); FIELD(run.offscreen_distance); FIELD(run.distance);
        return string_ref(p,a->u.run.animation_override,&v->u.run.animation_override);
    case MARVEL_EXT_SPAWN_SHAKE:
        FLAG(shake.can_rumble); FIELD(shake.playback_duration); FIELD(shake.delay_initial);
        FIELD(shake.delay_repeat); FIELD(shake.duration); ARRAY(shake.intensity,shake.intensity,2); break;
    case MARVEL_EXT_SPAWN_COLOR_SHIFT:
        FLAG(color_shift.fire_and_forget); FIELD(color_shift.frame_interval);
        VALUE(color_shift.mode,color_shift.mode);
        if(a->u.color_shift.count>p->b->step_capacity-p->steps||
           a->u.color_shift.count>UINT32_MAX-p->steps)
            return reject(p,MARVEL_EXT_RECIPE_NO_CAPACITY);
        p->color_first=p->steps;
        p->color_count=a->u.color_shift.count;
        v->u.color_shift.steps=(MarvelExtRows){(uint32_t)p->steps,(uint32_t)p->color_count};
        break;
    case MARVEL_EXT_SPAWN_DROP_ATTACK_ANTIC:
        FIELD(drop_antic.duration); FIELD(drop_antic.fx_duration); ARRAY(drop_antic.target_area,drop_antic.target_area,2);
        return string_ref(p,a->u.drop_antic.ground_fx,&v->u.drop_antic.ground_fx);
    case MARVEL_EXT_SPAWN_DROP_ATTACK:
        FLAG(drop_attack.despawn_on_impact); FIELD(drop_attack.impact_radius); FIELD(drop_attack.speed);
        v->u.drop_attack.drop_attack=attack_ref(a->u.drop_attack.drop_attack);
        v->u.drop_attack.impact_attack=attack_ref(a->u.drop_attack.impact_attack);
        return string_ref(p,a->u.drop_attack.actor,&v->u.drop_attack.actor);
    default: return reject(p,MARVEL_EXT_RECIPE_UNKNOWN_DECODED_KIND);
    }
#undef COPY
#undef FIELD
#undef ARRAY
#undef VALUE
#undef FLAG
    return true;
}
static bool start(void *ctx,size_t recipe,size_t count)
{
    RecipeProjection *p=ctx;
    p->issue.recipe=recipe;
    p->issue.action=p->issue.step=SIZE_MAX;
    p->issue.decoded_kind=-1;
    if(p->open||p->finished||recipe!=p->recipes)
        return reject(p,MARVEL_EXT_RECIPE_BAD_CALLBACK_ORDER);
    if(p->recipes>=p->b->recipe_capacity||p->recipes==UINT32_MAX||
       count>p->b->action_capacity-p->actions||count>UINT32_MAX-p->actions)
        return reject(p,MARVEL_EXT_RECIPE_NO_CAPACITY);
    p->open=true;
    p->first=p->actions;
    p->count=count;
    return true;
}
static bool action(void *ctx,size_t recipe,size_t i,const MarvelCookedSpawnAction *a)
{
    RecipeProjection *p=ctx;
    p->issue.recipe=recipe; p->issue.action=i; p->issue.step=SIZE_MAX;
    p->issue.decoded_kind=(int64_t)a->kind;
    if(!p->open||recipe!=p->recipes||i!=p->actions-p->first||i>=p->count||
       p->steps-p->color_first!=p->color_count)
        return reject(p,MARVEL_EXT_RECIPE_BAD_CALLBACK_ORDER);
    p->color_first=p->steps;
    p->color_count=0;
    MarvelExtSpawnAction v={0};
    if(!action_fields(p,a,&v)) return false;
    p->b->actions[p->actions++]=v;
    return true;
}
static bool step(void *ctx,size_t recipe,size_t i,size_t j,const MarvelCookedColorShiftStep *s)
{
    RecipeProjection *p=ctx;
    p->issue.recipe=recipe; p->issue.action=i; p->issue.step=j;
    if(!p->open||recipe!=p->recipes||p->actions==p->first||
       i!=p->actions-p->first-1||p->b->actions[p->actions-1].kind!=MARVEL_EXT_SPAWN_COLOR_SHIFT||
       j!=p->steps-p->color_first||j>=p->color_count)
        return reject(p,MARVEL_EXT_RECIPE_BAD_CALLBACK_ORDER);
    MarvelExtSpawnColorStep *v=&p->b->steps[p->steps++];
    memcpy(v->rgba,s->rgba,sizeof v->rgba);
    bits(&v->duration,&s->duration,1);
    return true;
}
static bool end(void *ctx,size_t recipe,MarvelCookedGuid id,MarvelCookedBytes name)
{
    RecipeProjection *p=ctx;
    p->issue.recipe=recipe; p->issue.action=p->issue.step=SIZE_MAX; p->issue.decoded_kind=-1;
    if(!p->open||recipe!=p->recipes||p->actions-p->first!=p->count||
       p->steps-p->color_first!=p->color_count)
        return reject(p,MARVEL_EXT_RECIPE_BAD_CALLBACK_ORDER);
    MarvelExtSpawnRecipeIndex v={.id=key(id),.actions={(uint32_t)p->first,(uint32_t)p->count}};
    if(!string_ref(p,name,&v.name)) return false;
    p->b->recipes[p->recipes++]=v;
    p->open=false;
    return true;
}
static bool finish(void *ctx,size_t recipes)
{
    RecipeProjection *p=ctx;
    if(p->open||p->finished||recipes!=p->recipes)
        return reject(p,MARVEL_EXT_RECIPE_BAD_CALLBACK_ORDER);
    p->finished=true;
    return true;
}
MarvelExtRecipeProjectStatus marvel_project_spawn_recipes(MarvelCookedBytes content,
    const MarvelExtRecipeBuffers *b,MarvelExtIntern intern,void *ctx,MarvelExtRecipeCounts *out,
    MarvelExtRecipeProjectIssue *issue)
{
    RecipeProjection p={.b=b,.intern=intern,.ctx=ctx,.issue={
        .recipe=SIZE_MAX,.action=SIZE_MAX,.step=SIZE_MAX,.decoded_kind=-1}};
    if(issue) *issue=p.issue;
    if(!b||!intern||!out||sizeof(float)!=sizeof(MarvelExtF32)||(b->recipe_capacity&&!b->recipes)||
       (b->action_capacity&&!b->actions)||(b->step_capacity&&!b->steps))
        return MARVEL_EXT_RECIPE_INVALID_INPUT;
    const MarvelCookedSpawnSequenceOps ops={
        .ctx=&p,.sequence_start=start,.action=action,.color_step=step,.sequence_end=end,.finish=finish};
    p.issue.wire_status=marvel_cooked_spawn_sequences_read(content,&ops,&p.issue.wire_issue);
    if(issue) *issue=p.issue;
    if(p.status!=MARVEL_EXT_RECIPE_OK) return p.status;
    if(p.issue.wire_status!=MARVEL_COOKED_ACTION_OK) return MARVEL_EXT_RECIPE_WIRE_ERROR;
    if(!p.finished) return MARVEL_EXT_RECIPE_BAD_CALLBACK_ORDER;
    *out=(MarvelExtRecipeCounts){(uint32_t)p.recipes,(uint32_t)p.actions,(uint32_t)p.steps};
    return MARVEL_EXT_RECIPE_OK;
}
