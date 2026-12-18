#include "marvel_flight_settings_projection.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

#define ROW(source,field) {source,offsetof(MarvelFlightSettings,field)}
static const struct Binding { const char *name; size_t offset; } binding[]={
    ROW("FlightFloorOffset",flight_floor_offset),
    ROW("FlyingDragAcceleration",fly_drag_accel),
    ROW("FlyingDragDeceleration",fly_drag_decel),
    ROW("FlyingZAcceleration",fly_z_accel),
    ROW("FlyingZMaxSpeed",fly_z_max),
    ROW("JumpImpulse",jump_impulse)
};
#undef ROW
enum { N=sizeof binding/sizeof binding[0] };

bool marvel_flight_source_field(MarvelFlightSourceSettings *s,const MarvelCookedGlobalField *f)
{
    if(!s||!f||!f->owner||!f->name) return false;
    if(f->list||strcmp(f->owner,"GameSettings")) return true;
    for(unsigned i=0;i<N;++i) if(!strcmp(f->name,binding[i].name)){
        if((s->seen&(1u<<i))||f->kind!=MARVEL_GLOBAL_F32||f->width!=1||!isfinite(f->u.floats[0]))
            return false;
        memcpy((char *)&s->values+binding[i].offset,f->u.floats,sizeof(float));
        s->seen|=1u<<i;
        break;
    }
    return true;
}

bool marvel_flight_source_finish(const MarvelFlightSourceSettings *s,MarvelCookedGameSettingsResult eof,
                                 MarvelFlightSettings *out)
{
    if(!s||!out||eof!=MARVEL_GAME_SETTINGS_OK||s->seen!=((1u<<N)-1)||
       s->values.flight_floor_offset<=0.f) return false;
    *out=s->values;
    return true;
}
