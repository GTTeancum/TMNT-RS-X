#include "marvel_enemy_attack_occurrence_prep.h"

#include <string.h>

typedef struct OccurrenceCapture {
    MarvelEnemyAttackOccurrence out;
    const char *list_field;
    unsigned seen;
} OccurrenceCapture;

enum { SEEN_LIST=1, SEEN_STEPS=2, SEEN_SETTINGS=4, SEEN_STATE=8, SEEN_ATTACK=16 };

static bool first(OccurrenceCapture *c,unsigned bit)
{
    if(c->seen&bit) return false;
    c->seen|=bit;
    return true;
}

static bool guid_has_value(MarvelCookedGuid id)
{
    for(size_t i=0;i<sizeof id.identity;++i) if(id.identity[i]) return true;
    return false;
}

static bool occurrence_field(void *context,const MarvelCookedRoleField *f)
{
    OccurrenceCapture *c=context;
    if(!f->depth){
        if(strcmp(f->owner,"Enemy")||strcmp(f->name,c->list_field)) return true;
        if(f->kind!=MARVEL_ROLE_LIST_COUNT||!first(c,SEEN_LIST)) return false;
        c->out.list_count=f->value.count;
        return true;
    }
    if(strcmp(f->list[0],c->list_field)||f->index[0]!=c->out.settings_ordinal)
        return true;
    if(f->depth==1&&!strcmp(f->owner,"EnemyAttackSettings")){
        if(!strcmp(f->name,"AttackList")){
            if(f->kind!=MARVEL_ROLE_LIST_COUNT||!first(c,SEEN_STEPS)) return false;
            c->out.step_count=f->value.count;
        } else if(!strcmp(f->name,"ID")){
            if(f->kind!=MARVEL_ROLE_GUID||f->width!=1||f->wire_type.size||
               !first(c,SEEN_SETTINGS)) return false;
            c->out.settings_id=f->value.guid[0];
        } else if(!strcmp(f->name,"EnemyAttackState")){
            if(f->kind!=MARVEL_ROLE_STRING||f->width!=2||
               !marvel_cooked_string_equals(f->wire_type,"ParisSerializer.EnemyAttackStateIDReadWriter")||
               !first(c,SEEN_STATE)) return false;
            c->out.state_name=f->value.text[1];
        }
    } else if(f->depth==2&&!strcmp(f->owner,"CharacterAttackInfo")&&
              !strcmp(f->list[1],"AttackList")&&f->index[1]==c->out.step_ordinal&&
              !strcmp(f->name,"AttackID")){
        if(f->kind!=MARVEL_ROLE_GUID||f->width!=2||
           !marvel_cooked_string_equals(f->wire_type,"ParisSerializer.AttackIDReadWriter")||
           !first(c,SEEN_ATTACK)) return false;
        c->out.final_attack_id=f->value.guid[1];
    }
    return true;
}

bool marvel_enemy_attack_project_occurrence(const MarvelCookedObjectPrefix *row,
    size_t object_ordinal,MarvelCookedReader *bounded_row,MarvelEnemyAttackListFamily family,
    size_t settings_ordinal,uint8_t step_ordinal,MarvelEnemyAttackOccurrence *out)
{
    if(!row||!row->reader_name.data||!bounded_row||!bounded_row->bytes.data||
       bounded_row->at>bounded_row->bytes.size||!out||
       (family!=MARVEL_ENEMY_ATTACK_LIST_MELEE&&family!=MARVEL_ENEMY_ATTACK_LIST_RANGED))
        return false;
    const MarvelCookedStageType type=marvel_cooked_stage01_role_type(row->reader_name);
    switch(type) {
    case MARVEL_COOKED_STAGE_ENEMY:
    case MARVEL_COOKED_STAGE_ENEMY_RUSHER:
    case MARVEL_COOKED_STAGE_TROOPER_SHIELD:
    case MARVEL_COOKED_STAGE_BEETLE:
        break;
    default: return false;
    }
    MarvelCookedReader cursor=*bounded_row;
    OccurrenceCapture c={0};
    c.list_field=family==MARVEL_ENEMY_ATTACK_LIST_MELEE?"MeleeAttacks":"RangedAttacks";
    c.out.family=family;
    c.out.actor_reader=row->reader_name;
    c.out.actor_row_id=row->id;
    c.out.object_ordinal=object_ordinal;
    c.out.settings_ordinal=settings_ordinal;
    c.out.step_ordinal=step_ordinal;
    if(!marvel_cooked_stage01_role_read(&cursor,type,occurrence_field,&c)||
       cursor.at!=cursor.bytes.size||
       c.seen!=(SEEN_LIST|SEEN_STEPS|SEEN_SETTINGS|SEEN_STATE|SEEN_ATTACK)||
       settings_ordinal>=c.out.list_count||step_ordinal>=c.out.step_count||
       !guid_has_value(c.out.final_attack_id))
        return false;
    *bounded_row=cursor;
    *out=c.out;
    return true;
}
