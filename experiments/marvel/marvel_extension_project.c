#include "marvel_extension_project.h"

#include <string.h>

static MarvelExtId id(MarvelCookedGuid in)
{
    MarvelExtId out;
    memcpy(out.bytes,in.identity,sizeof out.bytes);
    return out;
}

static bool text(MarvelExtIntern intern,void *ctx,MarvelCookedBytes s,MarvelExtText *out)
{
    if(!s.size) {
        *out=(MarvelExtText){0};
        return true;
    }
    return s.data&&s.size<=UINT32_MAX&&intern(ctx,s.data,s.size,out)&&
           out->length==s.size&&out->length<=UINT32_MAX-out->offset;
}

static bool rows(uint32_t first,size_t count,MarvelExtRows *out)
{
    if(count>UINT32_MAX-first) return false;
    *out=(MarvelExtRows){first,(uint32_t)count};
    return true;
}

static uint32_t kind(MarvelCookedStageChallengeType type)
{
    switch(type) {
    case MARVEL_STAGE_CHALLENGE_BREAKABLE_SPAWNER: return MARVEL_EXT_OBJECTIVE_BREAKABLE_SPAWNER;
    case MARVEL_STAGE_CHALLENGE_DRONE_DETECT: return MARVEL_EXT_OBJECTIVE_DRONE_DETECT;
    case MARVEL_STAGE_CHALLENGE_PATH_SELECTION: return MARVEL_EXT_OBJECTIVE_PATH_SELECTION_UNSUPPORTED;
    case MARVEL_STAGE_CHALLENGE_AVOID_ATTACK: return MARVEL_EXT_OBJECTIVE_AVOID_ATTACK;
    case MARVEL_STAGE_CHALLENGE_BREAKABLE_DEATH: return MARVEL_EXT_OBJECTIVE_BREAKABLE_DEATH;
    case MARVEL_STAGE_CHALLENGE_MULTI_HIT: return MARVEL_EXT_OBJECTIVE_MULTI_HIT;
    case MARVEL_STAGE_CHALLENGE_DEFEAT_ENEMIES: return MARVEL_EXT_OBJECTIVE_DEFEAT_ENEMIES;
    case MARVEL_STAGE_CHALLENGE_SPECIAL_ATTACK: return MARVEL_EXT_OBJECTIVE_SPECIAL_ATTACK;
    case MARVEL_STAGE_CHALLENGE_TOSSED_IN_PIT: return MARVEL_EXT_OBJECTIVE_TOSSED_IN_PIT;
    case MARVEL_STAGE_CHALLENGE_PERFORM_HIT: return MARVEL_EXT_OBJECTIVE_PERFORM_HIT;
    }
    return 0;
}

bool marvel_project_objective_stage(const MarvelCookedStageRow *s,uint32_t first,
    MarvelExtIntern intern,void *ctx,MarvelExtObjectiveStage *out)
{
    if(!s||!s->game_stage||!s->name.size||!intern||!out) return false;
    MarvelExtObjectiveStage v={.source_stage_index=s->index};
    if(!rows(first,s->challenge_count,&v.objectives)||!text(intern,ctx,s->name,&v.stage_key))
        return false;
    *out=v;
    return true;
}

bool marvel_project_objective(const MarvelCookedStageChallenge *s,uint32_t af,
    MarvelExtAttackRef *a,size_t ac,uint32_t tf,MarvelExtText *targets,size_t tc,
    MarvelExtIntern intern,void *ctx,MarvelExtObjective *out)
{
    if(!s||!intern||!out||s->attack_count>ac||s->target_count>tc||
       (s->attack_count&&!a)||(s->target_count&&!targets)) return false;
    MarvelExtObjective v={.kind=kind(s->kind),.id=id(s->id),.count=s->count};
    if(!v.kind||!rows(af,s->attack_count,&v.attacks)||!rows(tf,s->target_count,&v.targets))
        return false;
    for(size_t i=0;i<s->attack_count;++i) {
        MarvelCookedStageAttackRef pair;
        if(!marvel_cooked_stage_challenge_attack_at(s,i,&pair)) return false;
        a[i]=(MarvelExtAttackRef){id(pair.indexed),id(pair.id)};
    }
    for(size_t i=0;i<s->target_count;++i) {
        MarvelCookedBytes value;
        if(!marvel_cooked_stage_challenge_target_at(s,i,&value)||
           !text(intern,ctx,value,&targets[i])) return false;
    }
    if(!text(intern,ctx,s->cosmic_cube_reward,&v.reward_cube)||
       !text(intern,ctx,s->title,&v.title)||!text(intern,ctx,s->title_completed,&v.completed)||
       !text(intern,ctx,s->title_failed,&v.failed)||!text(intern,ctx,s->title_update,&v.updated)||
       !text(intern,ctx,s->attack_name,&v.attack_label)||!text(intern,ctx,s->character,&v.character)||
       !text(intern,ctx,s->specific_section,&v.specific_section)||
       !text(intern,ctx,s->target_scene,&v.target_scene)) return false;
    *out=v;
    return true;
}

bool marvel_project_spawn_field(void *ctx,const MarvelCookedRoleField *f)
{
    MarvelExtSpawnProjection *p=ctx;
    if(!p||!f||!f->owner||!f->name) return false;
    if(f->depth==1&&f->list[0]&&!strcmp(f->list[0],"SpawnSequences")) {
        if(!p->list_seen||p->written>=p->expected||f->index[0]!=p->written||
           strcmp(f->owner,"SpawnSequenceIDForList")||strcmp(f->name,"Sequence")||
           f->kind!=MARVEL_ROLE_GUID||f->width!=1||
           !marvel_cooked_string_equals(f->wire_type,"ParisSerializer.SpawnSequenceIDReadWriter"))
            return false;
        p->recipes[p->written++]=id(f->value.guid[0]);
        return true;
    }
    if(f->depth||strcmp(f->owner,"Enemy")) return true;
    if(!strcmp(f->name,"SpawnSequences")) {
        if(p->list_seen||f->kind!=MARVEL_ROLE_LIST_COUNT||f->value.count>p->capacity||
           f->value.count>UINT32_MAX||(f->value.count&&!p->recipes)) return false;
        p->list_seen=true;
        p->expected=f->value.count;
    } else if(!strcmp(f->name,"SpawnSequenceAttackID")) {
        if(p->attack_seen||f->kind!=MARVEL_ROLE_GUID||f->width!=1||
           !marvel_cooked_string_equals(f->wire_type,"ParisSerializer.EnemyAttackIDReadWriter"))
            return false;
        p->attack_seen=true;
        p->spawn_attack=f->value.guid[0];
    } else if(!strcmp(f->name,"SpawnSequenceAttackIgnoreMoveToStart")) {
        if(p->ignore_seen||f->kind!=MARVEL_ROLE_BOOL) return false;
        p->ignore_seen=true;
        p->ignore_move=f->value.flag;
    } else if(!strcmp(f->name,"SpawnSequenceAttackUseEnemyAttackDirection")) {
        if(p->direction_seen||f->kind!=MARVEL_ROLE_BOOL) return false;
        p->direction_seen=true;
        p->use_direction=f->value.flag;
    } else if(!strcmp(f->name,"SpawnSequenceCustomAnimation")) {
        if(p->animation_seen||f->kind!=MARVEL_ROLE_STRING||f->width!=1||
           !marvel_cooked_string_equals(f->wire_type,"ParisSerializer.AnimationIDReadWriter"))
            return false;
        p->animation_seen=true;
        p->custom_animation=f->value.text[0];
    }
    return true;
}

bool marvel_project_spawn_owner(const MarvelExtSpawnProjection *p,uint32_t k,
    MarvelCookedBytes container,uint32_t ordinal,MarvelCookedGuid actor,
    uint32_t first,const MarvelCookedGuid *legacy,MarvelExtIntern intern,void *ctx,MarvelExtSpawnOwner *out)
{
    if(!p||!p->list_seen||!p->attack_seen||!p->ignore_seen||!p->direction_seen||
       !p->animation_seen||p->written!=p->expected||!container.size||!intern||!out||
       (k!=MARVEL_EXT_SPAWN_OWNER_INLINE_SCENE_ROW&&k!=MARVEL_EXT_SPAWN_OWNER_POOL_TEMPLATE_ROW))
        return false;
    MarvelExtSpawnOwner v={.owner_kind=k,.source_row=ordinal,.authored_object_id=id(actor),
        .spawn_attack=id(p->spawn_attack),.spawn_attack_ignore_move_to_start=p->ignore_move,
        .spawn_attack_use_enemy_direction=p->use_direction};
    if(legacy) {
        v.has_legacy_ref=1;
        v.legacy_ref=id(*legacy);
    }
    if(!rows(first,p->written,&v.recipes)||!text(intern,ctx,container,&v.source_container)||
       !text(intern,ctx,p->custom_animation,&v.spawn_custom_animation)) return false;
    *out=v;
    return true;
}
