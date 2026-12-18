#include "marvel_shield_charger_choice.h"

bool marvel_shield_charger_choice_bonus(const MarvelShieldChargerChoiceOps *o,
    const void *actor,const void *settings,int32_t *extra_chance)
{
    int32_t i;
    bool block;
    if(!o||!actor||!settings||!extra_chance||!o->read_bound_index||
       !o->read_in_source_block||!o->read_bound_index(o->ctx,actor,settings,&i)||
       !o->read_in_source_block(o->ctx,actor,&block))
        return false;
    if(!block&&i==0){
        *extra_chance=100;
        return true;
    }
    if(!o->read_in_source_block(o->ctx,actor,&block)) return false;
    /* Else the actual base Enemy modifier admits with zero. */
    *extra_chance=block&&i>0?100:0;
    return true;
}
