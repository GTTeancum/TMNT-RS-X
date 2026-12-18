#include "marvel_enemy_flight_prep.h"

#include <string.h>

typedef struct FlightFields {
    MarvelEnemyFlightPrep out;
    unsigned seen;
} FlightFields;

static bool flight_field(void *ctx,const MarvelCookedRoleField *f)
{
    static const char *const names[]={
        "IsFlyingType","StartFlying","CanSwitchFlyingToTarget",
        "FlyLimitedByCamBlockSettings","SwitchFlyingToTargetDelayInitial",
        "SwitchFlyingToTargetDelay","FlyingRecoverDelay",
        "IdleAnimFlying","RunAnimFlying","BlockAnimFlying"
    };
    FlightFields *v=ctx;
    if(f->depth||strcmp(f->owner,"Enemy")) return true;
    unsigned i;
    for(i=0;i<sizeof names/sizeof names[0];++i)
        if(!strcmp(f->name,names[i])) break;
    if(i==sizeof names/sizeof names[0]) return true;
    if(v->seen&(1u<<i)) return false;
    if(i<4) {
        if(f->kind!=MARVEL_ROLE_BOOL||f->width!=1||f->wire_type.size)
            return false;
        switch(i) {
        case 0:v->out.is_flying_type=f->value.flag;break;
        case 1:v->out.start_flying=f->value.flag;break;
        case 2:v->out.can_switch_flying_to_target=f->value.flag;break;
        case 3:v->out.fly_limited_by_camblock_settings=f->value.flag;break;
        }
    } else if(i<7) {
        if(f->kind!=MARVEL_ROLE_F32||f->width!=2||f->wire_type.size)
            return false;
        float *range=i==4?v->out.switch_delay_initial:
            i==5?v->out.switch_delay:v->out.recover_delay;
        range[0]=f->value.floatv[0];
        range[1]=f->value.floatv[1];
    } else {
        if(f->kind!=MARVEL_ROLE_STRING||f->width!=1||
           !marvel_cooked_string_equals(f->wire_type,"ParisSerializer.AnimationIDReadWriter"))
            return false;
        switch(i) {
        case 7:v->out.idle_anim_flying=f->value.text[0];break;
        case 8:v->out.run_anim_flying=f->value.text[0];break;
        case 9:v->out.block_anim_flying=f->value.text[0];break;
        }
    }
    v->seen|=1u<<i;
    return true;
}

bool marvel_enemy_flight_project(const MarvelCookedObjectPrefix *source,
    MarvelCookedReader *bounded_row,MarvelEnemyFlightPrep *out)
{
    if(!source||!source->reader_name.data||!bounded_row||
       !bounded_row->bytes.data||bounded_row->at>bounded_row->bytes.size||!out)
        return false;
    const MarvelCookedStageType type=marvel_cooked_stage01_role_type(source->reader_name);
    switch(type) {
    case MARVEL_COOKED_STAGE_ENEMY:
    case MARVEL_COOKED_STAGE_ENEMY_RUSHER:
    case MARVEL_COOKED_STAGE_TROOPER_SHIELD:
    case MARVEL_COOKED_STAGE_BEETLE:
        break;
    default: return false;
    }
    MarvelCookedReader probe=*bounded_row;
    FlightFields v={0};
    if(!marvel_cooked_stage01_role_read(&probe,type,flight_field,&v)||
       probe.at!=probe.bytes.size||v.seen!=((1u<<10)-1u))
        return false;
    *bounded_row=probe;
    *out=v.out;
    return true;
}
