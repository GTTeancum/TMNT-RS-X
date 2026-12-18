#include "marvel_fixed_hero_slot.h"

#include <limits.h>
#include <math.h>

bool marvel_fixed_hero_bind(const MarvelFixedHeroOps *o,MarvelHeroIdentity actor,MarvelFixedHeroBinding *out)
{
    if (!o||!actor||!out||!o->read_actor_slot||!o->attach_native_health_owner) return false;
    MarvelHeroIdentity seat=0;
    uint32_t index=0,limit=0,count=0;
    if (!o->read_actor_slot(o->ctx,actor,&seat,&index,&limit,&count)||
        !seat||!limit||limit>count||index>=count) return false;
    MarvelFixedHeroBinding result={.actor=actor,.own={seat,index},
                                                 .alternate={seat,(index+1u)%limit}};
    /* Actual native setter installs health-stat before setup attacks and
     * Activate; does not take its reference from CurrentHeroIndex. */
    if (!o->attach_native_health_owner(o->ctx,&result)) return false;
    *out=result;
    return true;
}

static bool bound(const MarvelFixedHeroOps *o,const MarvelFixedHeroBinding *b)
{
    return o&&b&&b->actor&&b->own.seat&&b->alternate.seat==b->own.seat;
}

bool marvel_fixed_hero_read_hp(const MarvelFixedHeroOps *o,const MarvelFixedHeroBinding *b,
                              MarvelSharedNativeHP *out)
{
    return bound(o,b)&&out&&o->read_shared_native_hp&&o->read_shared_native_hp(o->ctx,b->own,out);
}

bool marvel_fixed_hero_read_resources(const MarvelFixedHeroOps *o,const MarvelFixedHeroBinding *b,
                                      bool alternate,MarvelHeroRuntimeResources *out)
{
    return bound(o,b)&&out&&o->read_resources&&o->read_resources(o->ctx,alternate?b->alternate:b->own,out);
}

bool marvel_fixed_hero_recover_target(const MarvelFixedHeroOps *o,const MarvelFixedHeroBinding *b,int32_t *value)
{
    MarvelSharedNativeHP hp={0};
    if (!value||!marvel_fixed_hero_read_hp(o,b,&hp)) return false;
    if (hp.hp<=0) {*value=0;return true;}
    MarvelHeroRuntimeResources slot={0};
    if (!marvel_fixed_hero_read_resources(o,b,false,&slot)) return false;
    *value=slot.hp_to_recover;
    return true;
}

bool marvel_fixed_hero_set_recover_target(const MarvelFixedHeroOps *o,const MarvelFixedHeroBinding *b,int32_t value)
{
    MarvelHeroRuntimeResources slot={0};
    if (!marvel_fixed_hero_read_resources(o,b,false,&slot)) return false;
    /* Source compares requested input with the underlying current field,
     * not its dead-masked getter or the result after the slot's clamp. */
    if (slot.hp_to_recover==value) return true;
    return o->set_recover_target_raw&&o->set_recover_target_raw(o->ctx,b->own,value)&&
           o->reset_actor_recovery_delay&&o->reset_actor_recovery_delay(o->ctx,b->actor);
}

int32_t marvel_fixed_hero_hp_floor(int32_t native_min,bool stage_exists,bool is_prologue)
{
    return stage_exists&&is_prologue?1:native_min;
}

bool marvel_fixed_hero_start_game_fields(int32_t starting_hp,int32_t bar,int32_t extra_hp,
                                         int32_t focus,MarvelHeroStartGameFields *out)
{
    if (!out||starting_hp<0||bar<=0||extra_hp<0||focus<0||extra_hp>INT32_MAX-starting_hp) return false;
    *out=(MarvelHeroStartGameFields){.max_hp=starting_hp+extra_hp,.max_energy=bar,
                                   .energy_cost_scale=1.0f-(float)focus*0.25f};
    return true;
}

bool marvel_fixed_hero_start_level_fields(bool owner,bool arcade,MarvelSharedNativeHP hp,
    MarvelHeroRuntimeResources slot,MarvelHeroStartLevelFields *out)
{
    if (!out) return false;
    *out=(MarvelHeroStartLevelFields){0};
    if (!owner) return true;
    if (hp.max_hp<0||slot.max_energy<0||slot.max_ammo<0) return false;
    *out=(MarvelHeroStartLevelFields){.apply=true,.write_hp=!arcade||hp.hp>hp.max_hp,.hp=hp.max_hp,
         .recover_target=0,.energy=slot.max_energy,.energy_regen_timer=0.0f,.ammo=slot.max_ammo};
    return true;
}
