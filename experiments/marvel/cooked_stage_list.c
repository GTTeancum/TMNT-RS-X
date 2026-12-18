#include "cooked_stage_list.h"
#include <string.h>
#define PS "ParisSerializer."

typedef struct StageReader {
    MarvelCookedReader r;
    MarvelCookedStageListResult status;
    MarvelCookedStageListIssue *issue;
} StageReader;

static bool fail(StageReader *r,MarvelCookedStageListResult e,size_t at,MarvelCookedBytes tag)
{
    if(r->status==MARVEL_STAGE_LIST_OK) {
        r->status=e;
        if(r->issue) *r->issue=(MarvelCookedStageListIssue){at,tag};
    }
    return false;
}
static bool bad(StageReader *r) {return fail(r,MARVEL_STAGE_LIST_MALFORMED,r->r.at,(MarvelCookedBytes){0});}
static bool string(StageReader *r,MarvelCookedBytes *out) {return marvel_cooked_string(&r->r,out)||bad(r);}
static bool flag(StageReader *r,bool *out) {return marvel_cooked_flag(&r->r,out)||bad(r);}
static bool i32(StageReader *r,int32_t *out) {return marvel_cooked_i32(&r->r,out)||bad(r);}
static bool f32(StageReader *r,float *out) {return marvel_cooked_f32(&r->r,out)||bad(r);}
static bool guid(StageReader *r,MarvelCookedGuid *out) {return marvel_cooked_guid(&r->r,out)||bad(r);}
static bool count(StageReader *r,size_t *out)
{
    int32_t v;
    if(!i32(r,&v)) return false;
    if(v<0||(size_t)v>r->r.bytes.size-r->r.at) return bad(r);
    *out=(size_t)v;
    return true;
}
static bool tag(StageReader *r,const char *const names[],size_t n,size_t *index)
{
    MarvelCookedBytes in;
    size_t at=r->r.at;
    if(!string(r,&in)) return false;
    for(size_t i=0;i<n;++i)
        if(marvel_cooked_string_equals(in,names[i])) {
            if(index) *index=i;
            return true;
        }
    return fail(r,MARVEL_STAGE_LIST_UNSUPPORTED,at,in);
}
static bool expected(StageReader *r,const char *name)
{
    return tag(r,&name,1,NULL);
}
static bool typed_text(StageReader *r,const char *name,MarvelCookedBytes *out)
{
    return expected(r,name)&&string(r,out);
}
static MarvelCookedBytes section(const StageReader *r,size_t from)
{
    return (MarvelCookedBytes){r->r.bytes.data+from,r->r.at-from};
}
static bool string_array(StageReader *r,size_t *len,MarvelCookedBytes *out)
{
    if(!count(r,len)) return false;
    size_t from=r->r.at;
    for(size_t i=0;i<*len;++i) {
        MarvelCookedBytes s;
        if(!string(r,&s)) return false;
    }
    *out=section(r,from);
    return true;
}
static bool attack_ref(StageReader *r,MarvelCookedStageAttackRef *a)
{
    return expected(r,PS "CharacterAttackInfoReadWriter")&&expected(r,PS "AttackIDReadWriter")&&
           guid(r,&a->indexed)&&guid(r,&a->id);
}
static bool attack_array(StageReader *r,MarvelCookedStageChallenge *c)
{
    if(!string(r,&c->attack_name)||!count(r,&c->attack_count)) return false;
    size_t from=r->r.at;
    for(size_t i=0;i<c->attack_count;++i) {
        MarvelCookedStageAttackRef a;
        if(!attack_ref(r,&a)) return false;
    }
    c->attacks=section(r,from);
    return true;
}
static bool challenge(StageReader *r,MarvelCookedStageChallenge *c)
{
    static const char *const kinds[]={
        PS "BreakableSpawnerSpawnChallengeInfoReadWriter", PS "DroneDetectChallengeInfoReadWriter",
        PS "PathSelectionChallengeInfoReadWriter", PS "AvoidAttackChallengeInfoReadWriter",
        PS "BreakableDeathChallengeInfoReadWriter", PS "MultiHitChallengeInfoReadWriter",
        PS "DefeatEnemiesChallengeInfoReadWriter", PS "SpecialAttackChallengeInfoReadWriter",
        PS "TossedInPitChallengeInfoReadWriter", PS "PerformHitChallengeInfoReadWriter"
    };
    size_t i;
    if(!tag(r,kinds,sizeof kinds/sizeof kinds[0],&i)||
       !typed_text(r,PS "CosmicCubeIDReadWriter",&c->cosmic_cube_reward)||
       !i32(r,&c->count)||!guid(r,&c->id)||!string(r,&c->title)||!string(r,&c->title_completed)||
       !string(r,&c->title_failed)||!string(r,&c->title_update)) return false;
    c->kind=(MarvelCookedStageChallengeType)i;
    switch(c->kind) {
    case MARVEL_STAGE_CHALLENGE_BREAKABLE_SPAWNER: return true;
    case MARVEL_STAGE_CHALLENGE_DRONE_DETECT: return string(r,&c->specific_section);
    case MARVEL_STAGE_CHALLENGE_PATH_SELECTION: return string(r,&c->target_scene);
    case MARVEL_STAGE_CHALLENGE_AVOID_ATTACK: return attack_array(r,c);
    case MARVEL_STAGE_CHALLENGE_BREAKABLE_DEATH: return string_array(r,&c->target_count,&c->targets);
    case MARVEL_STAGE_CHALLENGE_MULTI_HIT:
    case MARVEL_STAGE_CHALLENGE_SPECIAL_ATTACK:
    case MARVEL_STAGE_CHALLENGE_PERFORM_HIT:
        return attack_array(r,c)&&typed_text(r,PS "CharacterIDReadWriter",&c->character);
    case MARVEL_STAGE_CHALLENGE_DEFEAT_ENEMIES:
        return attack_array(r,c)&&typed_text(r,PS "CharacterIDReadWriter",&c->character)&&
               string_array(r,&c->target_count,&c->targets);
    case MARVEL_STAGE_CHALLENGE_TOSSED_IN_PIT:
        return typed_text(r,PS "CharacterIDReadWriter",&c->character);
    }
    return bad(r);
}

static bool stage(StageReader *r,MarvelCookedStageRow *s,size_t owner,const MarvelCookedStageListOps *ops)
{
    static const char *const names[]={PS "StageDataReadWriter",PS "GameStageDataReadWriter"};
    size_t i;
    if(!tag(r,names,sizeof names/sizeof names[0],&i)||
       !string(r,&s->general_ending)||!flag(r,&s->has_character_specific_ending)||
       !i32(r,&s->index)||!string(r,&s->intro)||!flag(r,&s->is_last_level)||
       !string(r,&s->location_name)||!string(r,&s->name)||!string(r,&s->next_stages)||
       !f32(r,&s->post_boss_result_delay)||!string(r,&s->recommended_hero_internal_names)||
       !string_array(r,&s->room_count,&s->rooms)||!i32(r,&s->score_reward)||
       !flag(r,&s->skip_generic_intro_vo)||!string(r,&s->prerequisites)||
       !typed_text(r,PS "SoundIDReadWriter",&s->title_card_vo))
        return false;
    s->game_stage=i!=0;
    if(!s->game_stage) return true;
    if(!count(r,&s->challenge_count)) return false;
    for(size_t j=0;j<s->challenge_count;++j) {
        MarvelCookedStageChallenge c={0};
        if(!challenge(r,&c)) return false;
        if(ops&&ops->challenge&&!ops->challenge(ops->ctx,owner,j,&c))
            return fail(r,MARVEL_STAGE_LIST_REJECTED,r->r.at,(MarvelCookedBytes){0});
    }
    return typed_text(r,PS "CosmicCubeIDReadWriter",&s->cosmic_cube_id);
}

MarvelCookedStageListResult marvel_cooked_stage_list_read(MarvelCookedBytes b,const MarvelCookedStageListOps *o,
                                                        MarvelCookedStageListIssue *issue)
{
    StageReader r={{b,0},MARVEL_STAGE_LIST_OK,issue};
    size_t rows;
    if(issue) *issue=(MarvelCookedStageListIssue){0};
    if(!b.data) {bad(&r);return r.status;}
    if(!expected(&r,PS "StageListReadWriter")||!count(&r,&rows)) return r.status;
    for(size_t i=0;i<rows;++i) {
        MarvelCookedStageRow s={0};
        if(!stage(&r,&s,i,o)) return r.status;
        if(o&&o->stage&&!o->stage(o->ctx,i,&s)) {
            fail(&r,MARVEL_STAGE_LIST_REJECTED,r.r.at,(MarvelCookedBytes){0});
            return r.status;
        }
    }
    if(r.r.at!=b.size) bad(&r);
    return r.status;
}

typedef struct Find {
    MarvelCookedBytes name;
    MarvelCookedStageRow match;
    bool found;
} Find;
static bool match_stage(void *ctx,size_t index,const MarvelCookedStageRow *s)
{
    Find *f=ctx;
    (void)index;
    if(!f->found&&s->name.size==f->name.size&&!memcmp(s->name.data,f->name.data,f->name.size)) {
        f->found=true;
        f->match=*s;
    }
    return true;
}
MarvelCookedStageListResult marvel_cooked_stage_list_find(MarvelCookedBytes b,MarvelCookedBytes name,
                                                        MarvelCookedStageRow *out,MarvelCookedStageListIssue *i)
{
    if(!name.data||!out) {
        if(i) *i=(MarvelCookedStageListIssue){0};
        return MARVEL_STAGE_LIST_MALFORMED;
    }
    Find f={.name=name};
    MarvelCookedStageListOps ops={.ctx=&f,.stage=match_stage};
    MarvelCookedStageListResult s=marvel_cooked_stage_list_read(b,&ops,i);
    if(s!=MARVEL_STAGE_LIST_OK) return s;
    if(!f.found) return MARVEL_STAGE_LIST_NOT_FOUND;
    *out=f.match;
    return s;
}

static bool string_at(MarvelCookedBytes b,size_t i,size_t len,MarvelCookedBytes *out)
{
    if(!b.data||!out||i>=len) return false;
    MarvelCookedReader r={b,0};
    MarvelCookedBytes s;
    for(size_t j=0;j<=i;++j) if(!marvel_cooked_string(&r,&s)) return false;
    *out=s;
    return true;
}
bool marvel_cooked_stage_room_at(const MarvelCookedStageRow *s,size_t i,MarvelCookedBytes *out)
{
    return s&&string_at(s->rooms,i,s->room_count,out);
}
bool marvel_cooked_stage_challenge_target_at(const MarvelCookedStageChallenge *s,size_t i,MarvelCookedBytes *out)
{
    return s&&string_at(s->targets,i,s->target_count,out);
}
bool marvel_cooked_stage_challenge_attack_at(const MarvelCookedStageChallenge *s,size_t i,MarvelCookedStageAttackRef *out)
{
    if(!s||!out||!s->attacks.data||i>=s->attack_count) return false;
    StageReader r={{s->attacks,0},MARVEL_STAGE_LIST_OK,NULL};
    MarvelCookedStageAttackRef a;
    for(size_t j=0;j<=i;++j) if(!attack_ref(&r,&a)) return false;
    *out=a;
    return true;
}
