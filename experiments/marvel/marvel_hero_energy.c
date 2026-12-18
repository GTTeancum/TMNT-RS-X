#include "marvel_hero_energy.h"

#include <math.h>
#include <stdint.h>

static bool bound(const MarvelHeroEnergyOps *o,const MarvelFixedHeroBinding *b)
{
    return o&&b&&b->actor&&b->own.seat;
}
static bool scaled(int32_t authored,float scale,int32_t *out)
{
    const float product=(float)authored*scale;
    if (!isfinite(product)||(double)product< -2147483648.0||(double)product>=2147483648.0)
        return false; /* not an authored ordinary cost representable by managed conv.i4 */
    *out=(int32_t)product; /* truncates toward zero after float multiplication */
    return true;
}
static int32_t remaining(int32_t before,int32_t cost)
{
    /* Managed IL sub is unchecked, followed by Math.Max(0,value). */
    const uint32_t bits=(uint32_t)before-(uint32_t)cost;
    return bits<=(uint32_t)INT32_MAX?(int32_t)bits:0;
}
static bool use_health(const MarvelHeroEnergyOps *o,bool power,bool *old_school,int32_t *health_cost)
{
    *old_school=false;
    *health_cost=0;
    return !power||(o->old_school_specials&&o->old_school_specials(o->ctx,old_school,health_cost));
}
static bool debit_gate(const MarvelHeroEnergyOps *o,const MarvelFixedHeroBinding *b,bool *allowed)
{
    bool authority=false,dropping=false;
    *allowed=false;
    if (!o->read_authority||!o->read_authority(o->ctx,b->actor,&authority)) return false;
    if (!authority) return true;
    if (!o->read_spawn_dropping||!o->read_spawn_dropping(o->ctx,b->actor,&dropping)) return false;
    *allowed=!dropping;
    return true;
}

bool marvel_hero_energy_has_required(const MarvelHeroEnergyOps *o,const MarvelFixedHeroBinding *b,
                                     int32_t authored,bool power,bool *has_energy)
{
    if (!has_energy||!bound(o,b)) return false;
    bool hp_path=false;
    int32_t hp_cost=0;
    if (!use_health(o,power,&hp_path,&hp_cost)) return false;
    if (hp_path) {
        int32_t hp;
        if (!o->read_native_hp||!o->read_native_hp(o->ctx,b->own,&hp)) return false;
        *has_energy=hp>hp_cost; /* strict; infinite energy does not bypass this HP gate */
        return true;
    }
    int32_t energy,cost;
    float scale;
    if (!o->read_energy||!o->read_energy(o->ctx,b->own,&energy,&scale)||!scaled(authored,scale,&cost))
        return false;
    if (energy>=cost) {*has_energy=true;return true;}
    return o->infinite_energy&&o->infinite_energy(o->ctx,b->actor,has_energy);
}

bool marvel_hero_energy_try_consume(const MarvelHeroEnergyOps *o,const MarvelFixedHeroBinding *b,
                                    int32_t authored,bool power,bool *accepted)
{
    if (!accepted||!bound(o,b)) return false;
    *accepted=false;
    bool allowed=false,affordable=false;
    if (!debit_gate(o,b,&allowed)) return false;
    if (!allowed) return true; /* authority/drop rejection has no HUD, audio or rumble */
    if (!marvel_hero_energy_has_required(o,b,authored,power,&affordable)) return false;
    if (!affordable) {
        return o->depleted_sound_if_not_playing&&o->depleted_sound_if_not_playing(o->ctx,b->actor)&&
               o->depleted_rumble_if_controller&&o->depleted_rumble_if_controller(o->ctx,b->actor,0.0f,0.3f)&&
               o->broadcast_depleted_40&&o->broadcast_depleted_40(o->ctx,b->own.seat);
    }
    bool infinite=false;
    if (!o->infinite_energy||!o->infinite_energy(o->ctx,b->actor,&infinite)) return false;
    if (!infinite) {
        bool hp_path=false;
        int32_t hp_cost=0;
        if (!use_health(o,power,&hp_path,&hp_cost)) return false;
        if (hp_path) {
            int32_t current;
            if (!o->read_native_hp||!o->read_native_hp(o->ctx,b->own,&current)||
                !o->write_raw_slot_hp||!o->write_raw_slot_hp(o->ctx,b->own,remaining(current,hp_cost)))
                return false;
        } else {
            int32_t current,cost;
            float scale;
            if (!o->read_energy||!o->read_energy(o->ctx,b->own,&current,&scale)||!scaled(authored,scale,&cost)||
                !o->write_energy||!o->write_energy(o->ctx,b->own,remaining(current,cost)))
                return false;
        }
    }
    *accepted=true;
    return true;
}

bool marvel_hero_energy_charge_special(const MarvelHeroEnergyOps *o,const MarvelFixedHeroBinding *b,bool *accepted)
{
    if (!accepted||!bound(o,b)||!o->read_native_special) return false;
    *accepted=false;
    bool authority=false,dropping=false;
    MarvelHeroIdentity attack=0;
    int32_t cost=0;
    /* StartSpecial supplies _specialAttack, then TryStartAttack checks
     * authority, attack exists and spawn drop; TryConsumeEnergy checks auth
     * and drop again before its actual energy work. */
    if (!o->read_native_special(o->ctx,b->actor,&attack)||
        !o->read_authority||!o->read_authority(o->ctx,b->actor,&authority))
        return false;
    if (!authority||!attack) return true;
    if (!o->read_spawn_dropping||!o->read_spawn_dropping(o->ctx,b->actor,&dropping)) return false;
    if (dropping) return true;
    if (!o->read_authored_special_cost||!o->read_authored_special_cost(o->ctx,attack,&cost)) return false;
    return marvel_hero_energy_try_consume(o,b,cost,true,accepted);
}

bool marvel_hero_energy_team_special_preflight(const MarvelHeroEnergyOps *o,const MarvelFixedHeroBinding *initiator,
    const MarvelFixedHeroBinding *reserve,bool *affordable)
{
    if (!affordable||!bound(o,initiator)||!bound(o,reserve)||initiator->own.seat!=reserve->own.seat||
        initiator->own.index==reserve->own.index||!o->read_native_special||!o->read_team_help_team_special_cost)
        return false;
    *affordable=false;
    bool primary_accepts=false;
    MarvelHeroIdentity attack=0;
    int32_t primary_cost=0,partner_action_cost=0;
    if (!o->read_native_special(o->ctx,initiator->actor,&attack)||!attack||
        !o->read_authored_special_cost||!o->read_authored_special_cost(o->ctx,attack,&primary_cost)||
        !marvel_hero_energy_has_required(o,initiator,primary_cost,true,&primary_accepts))
        return false;
    if (!primary_accepts) return true;
    if (!o->read_team_help_team_special_cost(o->ctx,reserve->actor,&partner_action_cost)) return false;
    return marvel_hero_energy_has_required(o,reserve,partner_action_cost,true,affordable);
}
