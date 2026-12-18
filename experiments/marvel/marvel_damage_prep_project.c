#include "marvel_damage_prep_project.h"

#include <string.h>

enum {
    S_DIFFICULTY=1u, S_CRITICAL=2u, S_RESIST=4u, S_COSMIC_INTERVAL=8u, S_COSMIC_HITS=16u,
    S_REQUIRED=S_DIFFICULTY|S_CRITICAL|S_RESIST|S_COSMIC_INTERVAL|S_COSMIC_HITS
};

typedef struct SettingsSink {
    MarvelDamagePrepScalars values;
    MarvelDamagePrepTypeFacts type;
    const MarvelCookedBytes *wanted;
    unsigned seen;
    bool matched;
} SettingsSink;

static bool settings_field(void *ctx,const MarvelCookedGlobalField *f)
{
    SettingsSink *s=ctx;
    if(f->list||strcmp(f->owner,"GameSettings")) return true;

    unsigned bit;
    MarvelCookedGlobalKind kind=MARVEL_GLOBAL_F32;
    size_t width=1;
    if(!strcmp(f->name,"DamageDifficultyMultiplier")) {
        bit=S_DIFFICULTY;
        kind=MARVEL_GLOBAL_DIFFICULTY_F32;
        width=3;
    } else if(!strcmp(f->name,"DamageCriticalMultiplier")) {
        bit=S_CRITICAL;
    } else if(!strcmp(f->name,"DamageResistMultiplier")) {
        bit=S_RESIST;
    } else if(!strcmp(f->name,"CosmicDamageInterval")) {
        bit=S_COSMIC_INTERVAL;
    } else if(!strcmp(f->name,"CosmicDamageAdditionalHits")) {
        bit=S_COSMIC_HITS;
        kind=MARVEL_GLOBAL_I32;
    } else {
        return true;
    }
    if((s->seen&bit)||f->index||f->width!=width||f->kind!=kind) return false;

    switch(bit) {
    case S_DIFFICULTY:
        s->values.easy=f->u.floats[0];
        s->values.normal=f->u.floats[1];
        s->values.hard=f->u.floats[2];
        break;
    case S_CRITICAL: s->values.critical=f->u.floats[0]; break;
    case S_RESIST: s->values.resist=f->u.floats[0]; break;
    case S_COSMIC_INTERVAL: s->values.cosmic_damage_interval=f->u.floats[0]; break;
    case S_COSMIC_HITS: s->values.cosmic_damage_additional_hits=f->u.ints[0]; break;
    default:return false;
    }
    s->seen|=bit;
    return true;
}

static bool damage_type(void *ctx,size_t ordinal,const MarvelCookedDamageType *d)
{
    SettingsSink *s=ctx;
    (void)ordinal; /* caller retains requested identity, not a new ordinal ABI */
    const MarvelCookedBytes *wanted=s->wanted;
    if(wanted&&wanted->size&&d->name.size==wanted->size&&d->name.data&&
        !memcmp(wanted->data,d->name.data,wanted->size)) {
        s->type.elemental=(uint32_t)d->elemental;
        s->type.can_inflict_cosmic_hold=d->can_inflict_cosmic_hold;
        s->matched=true;
    }
    return true;
}

MarvelDamagePrepResult marvel_damage_project_settings(MarvelCookedBytes data,
    const MarvelCookedBytes *wanted,MarvelDamagePrepScalars *out,
    MarvelDamagePrepTypeFacts *type_out,MarvelCookedGameSettingsIssue *issue)
{
    if(!data.data||!out||((wanted!=NULL)!=(type_out!=NULL))||
        (wanted&&wanted->size&&!wanted->data))
        return MARVEL_DAMAGE_PREP_BAD_ARGUMENT;

    SettingsSink sink={.wanted=wanted};
    const MarvelCookedGameSettingsOps ops={.ctx=&sink,.field=settings_field,.damage=damage_type};
    /* The exact root reader owns its wire cursor and accepts only full EOF.
     * All visitor writes are provisional local facts; no focused fixture out. */
    switch(marvel_cooked_game_settings_read(data,&ops,NULL,issue)) {
    case MARVEL_GAME_SETTINGS_OK:break;
    case MARVEL_GAME_SETTINGS_UNSUPPORTED:return MARVEL_DAMAGE_PREP_SOURCE_UNSUPPORTED;
    case MARVEL_GAME_SETTINGS_REJECTED:return MARVEL_DAMAGE_PREP_FIELDS_REJECTED;
    default:return MARVEL_DAMAGE_PREP_SOURCE_INVALID;
    }
    if(sink.seen!=S_REQUIRED) return MARVEL_DAMAGE_PREP_FIELDS_REJECTED;
    if(wanted&&!sink.matched) return MARVEL_DAMAGE_PREP_TYPE_UNRESOLVED;

    *out=sink.values;
    if(type_out) *type_out=sink.type;
    return MARVEL_DAMAGE_PREP_OK;
}

enum { E_RESIST=1u, E_WEAK=2u, E_REQUIRED=E_RESIST|E_WEAK };
typedef struct EnemySink {
    MarvelDamagePrepEnemyFacts values;
    unsigned seen;
    bool rejected;
} EnemySink;

static bool enemy_field(void *ctx,const MarvelCookedRoleField *f)
{
    EnemySink *s=ctx;
    if(f->depth||strcmp(f->owner,"Enemy")) return true;

    unsigned bit;
    if(!strcmp(f->name,"DamageElementalResistance")) bit=E_RESIST;
    else if(!strcmp(f->name,"DamageElementalWeakness")) bit=E_WEAK;
    else return true;
    if((s->seen&bit)||f->width!=1||f->kind!=MARVEL_ROLE_I32) {
        s->rejected=true;
        return false;
    }

    if(bit==E_RESIST) s->values.resistance=(uint32_t)f->value.intv[0];
    else s->values.weakness=(uint32_t)f->value.intv[0];
    s->seen|=bit;
    return true;
}

MarvelDamagePrepResult marvel_damage_project_enemy(const MarvelCookedObjectPrefix *source,
    MarvelCookedReader *bounded_row,MarvelDamagePrepEnemyFacts *out)
{
    if(!source||!source->reader_name.data||!bounded_row||!out||
        !bounded_row->bytes.data||bounded_row->at>bounded_row->bytes.size)
        return MARVEL_DAMAGE_PREP_BAD_ARGUMENT;
    const MarvelCookedStageType type=marvel_cooked_stage01_role_type(source->reader_name);
    switch(type) {
    case MARVEL_COOKED_STAGE_ENEMY:
    case MARVEL_COOKED_STAGE_ENEMY_RUSHER:
    case MARVEL_COOKED_STAGE_TROOPER_SHIELD:
    case MARVEL_COOKED_STAGE_BEETLE:
        break;
    default:
        return MARVEL_DAMAGE_PREP_SOURCE_UNSUPPORTED;
    }
    MarvelCookedReader tmp=*bounded_row;
    EnemySink sink={0};
    if(!marvel_cooked_stage01_role_read(&tmp,type,enemy_field,&sink)||tmp.at!=tmp.bytes.size)
        return sink.rejected?MARVEL_DAMAGE_PREP_FIELDS_REJECTED:MARVEL_DAMAGE_PREP_SOURCE_INVALID;
    if(sink.seen!=E_REQUIRED) return MARVEL_DAMAGE_PREP_FIELDS_REJECTED;

    *out=sink.values;
    *bounded_row=tmp;
    return MARVEL_DAMAGE_PREP_OK;
}
