#include "marvel_partner_policy.h"

#include <math.h>

enum { SWAP_BACK_BUFFER=5, MAIN_HERO_INACTIVE_STATE=0, SWAP_ACTION_IDLE_STATE=5, ROLE_SEND_HERO_SWITCH=4 };

static bool seat(const MarvelPartnerOps *o,MarvelPartnerIdentity actor,MarvelPartnerSeatView *v)
{
    return o&&actor&&o->read_seat&&o->read_seat(o->ctx,actor,v);
}
static bool view(const MarvelPartnerOps *o,MarvelPartnerIdentity actor,MarvelPartnerActorView *v)
{
    return o&&actor&&o->read_actor&&o->read_actor(o->ctx,actor,v);
}
static bool roster(const MarvelPartnerOps *o,MarvelPartnerIdentity info,int i,MarvelPartnerSlotView *v)
{
    return o&&info&&o->read_roster_slot&&o->read_roster_slot(o->ctx,info,i,v);
}
static bool actor_index(const MarvelPartnerOps *o,MarvelPartnerIdentity info,int i,MarvelPartnerIdentity *actor)
{
    return o&&info&&o->scene_actor_for_hero&&o->scene_actor_for_hero(o->ctx,info,i,actor);
}
static bool next(const MarvelPartnerSeatView *s,int *index)
{
    if (!s->seat||s->hero_limit<=0||s->hero_limit>s->hero_count||
        s->current_index<0||s->current_index>=s->hero_limit)
        return false;
    *index=(s->current_index+1)%s->hero_limit;
    return true;
}

bool marvel_partner_is_active_hero(MarvelPartnerActorView a,MarvelPartnerSeatView s)
{
    return a.active&&a.state!=MAIN_HERO_INACTIVE_STATE&&a.seat&&a.seat==s.seat&&a.hero_index==s.current_index;
}
bool marvel_partner_is_active_player(MarvelPartnerActorView a,MarvelPartnerSeatView s)
{
    return marvel_partner_is_active_hero(a,s)&&a.hp>0;
}

bool marvel_partner_ready(const MarvelPartnerOps *o,MarvelPartnerIdentity actor,int index,bool *ready)
{
    MarvelPartnerSeatView s={0};
    if (!ready||!seat(o,actor,&s)||!s.seat) return false;
    *ready=false;
    if (s.actor_in_cutscene||s.just_swapped) return true;
    if (index<0||index>=s.hero_count) return false; /* native assumes a valid seat index for its Disabled read */
    MarvelPartnerSlotView slot={0};
    if (!roster(o,s.seat,index,&slot)) return false;
    if (slot.disabled||(slot.used&&slot.hp<=0)) return true;
    MarvelPartnerIdentity paired=0;
    if (!actor_index(o,s.seat,index,&paired)) return false;
    if (!paired) return true;
    MarvelPartnerActorView p={0};
    if (!view(o,paired,&p)) return false;
    *ready=!p.active; /* use raw Active, not has control or current index */
    return true;
}

bool marvel_partner_switch(const MarvelPartnerOps *o,MarvelPartnerIdentity old,int index,bool sound,MarvelTeamHelp reason)
{
    MarvelPartnerSeatView s={0};
    if ((unsigned)reason>MARVEL_TEAM_NONE||!seat(o,old,&s)||!s.seat||index<0||index>=s.hero_count)
        return false;
    MarvelPartnerIdentity target=0;
    if (!o->read_team_swap_target||!o->read_team_swap_target(o->ctx,old,&target)) return false;
    if (target) {
        MarvelPartnerActorView t={0};
        if (!view(o,target,&t)||!isfinite(t.z)) return false;
        if (t.z< -10.0f||!t.visible) target=0;
    }
    if (!o->set_current_index||!o->set_current_index(o->ctx,s.seat,index)||
        !o->set_just_swapped||!o->set_just_swapped(o->ctx,s.seat,true)) return false;
    MarvelPartnerIdentity entrant=0;
    if (!actor_index(o,s.seat,index,&entrant)) return false;
    if (entrant) {
        if (sound&&(!o->play_outgoing_swap_sound||!o->play_outgoing_swap_sound(o->ctx,old)||
                    !o->play_common_swap_sound||!o->play_common_swap_sound(o->ctx))) return false;
        if (!o->activate||!o->activate(o->ctx,entrant,old,target,reason)) return false;
    }
    MarvelPartnerActorView outgoing={0};
    if (!view(o,old,&outgoing)||
        (outgoing.scene&&(!o->notify_main_hud||!o->notify_main_hud(o->ctx,outgoing.scene,s.seat)))||
        !view(o,old,&outgoing)) return false;
    return outgoing.remote_role!=ROLE_SEND_HERO_SWITCH||
           (o->send_owner_77&&o->send_owner_77(o->ctx,old,index));
}

bool marvel_partner_check_tap(const MarvelPartnerOps *o,MarvelPartnerIdentity actor,bool *taken)
{
    MarvelPartnerSeatView s={0};
    if (!taken||!seat(o,actor,&s)||!s.seat) return false;
    *taken=false;
    if (s.hero_limit<=1) return true;
    bool buffered=false,released=false;
    if (!o->back_buffer||!o->back_buffer(o->ctx,actor,SWAP_BACK_BUFFER,false,&buffered)) return false;
    if (!buffered) return true;
    if (!o->swap_released||!o->swap_released(o->ctx,actor,&released)) return false;
    if (!released) return true;
    if (!o->clear_back_buffer||!o->clear_back_buffer(o->ctx,actor,SWAP_BACK_BUFFER)) return false;
    int i;
    bool ready=false,paid=false;
    if (!seat(o,actor,&s)||!next(&s,&i)||!marvel_partner_ready(o,actor,i,&ready)) return false;
    if (ready) {
        if (!seat(o,actor,&s)||!o->try_consume_energy||
            !o->try_consume_energy(o->ctx,actor,s.swap_cost,false,&paid)) return false;
        if (paid) {
            if (!seat(o,actor,&s)||!next(&s,&i)||!marvel_partner_switch(o,actor,i,true,MARVEL_TEAM_SWAP))
                return false;
            *taken=true;
            return true;
        }
    }
    MarvelPartnerSlotView slot={0};
    if (!seat(o,actor,&s)||!next(&s,&i)||!roster(o,s.seat,i,&slot)) return false;
    if (slot.used&&slot.hp<=0)
        return o->play_partner_ko_sound&&o->play_partner_ko_sound(o->ctx,actor);
    return true;
}

bool marvel_partner_refresh_buffer(float *buffer,bool press,bool held,float duration)
{
    if (!buffer||!isfinite(*buffer)||!isfinite(duration)) return false;
    if (press||(*buffer>0.0f&&held)) *buffer=duration;
    return true;
}

bool marvel_partner_clear_latch_at_post(const MarvelPartnerOps *o,MarvelPartnerIdentity actor,float scene_freeze)
{
    if (!isfinite(scene_freeze)) return false;
    if (scene_freeze>0.0f) return true;
    MarvelPartnerSeatView s={0};
    if (!seat(o,actor,&s)) return false;
    return !s.seat||(o->set_just_swapped&&o->set_just_swapped(o->ctx,s.seat,false));
}

static bool action(const MarvelPartnerOps *o,MarvelPartnerIdentity actor,MarvelPartnerActionField field,MarvelPartnerActionView *out)
{
    return o&&actor&&o->read_action&&o->read_action(o->ctx,actor,field,out);
}
static bool in_air(const MarvelPartnerOps *o,MarvelPartnerIdentity actor,bool *air)
{
    float offset;
    MarvelPartnerActorView v={0};
    if (!view(o,actor,&v)||!isfinite(v.z)||!isfinite(v.floor_ignoring_pits)||
        !o->read_flight_floor_offset||!o->read_flight_floor_offset(o->ctx,&offset)||!isfinite(offset))
        return false;
    *air=v.z-v.floor_ignoring_pits>offset*0.5f;
    return true;
}

bool marvel_partner_choose_entry_action(const MarvelPartnerOps *o,MarvelPartnerIdentity actor,MarvelTeamHelp kind,
                                         MarvelPartnerIdentity target,MarvelPartnerActionView *out)
{
    if (!out) return false;
    *out=(MarvelPartnerActionView){0};
    switch (kind) {
    case MARVEL_TEAM_SWAP: {
        if (!target) return true; /* native null-return before unused SecondaryPlayer alternative */
        bool air=false;
        return in_air(o,target,&air)&&action(o,actor,air?MARVEL_ACTION_AIR_SWAP:MARVEL_ACTION_GROUND_SWAP,out);
    }
    case MARVEL_TEAM_COMBO: {
        MarvelPartnerActionView air_action={0};
        if (!action(o,actor,MARVEL_ACTION_COMBO_AIR,&air_action)||!air_action.settings) return false;
        if (air_action.state!=SWAP_ACTION_IDLE_STATE) {
            MarvelPartnerIdentity other=target;
            if (!other) {
                MarvelPartnerSeatView s={0};
                int idx;
                if (!seat(o,actor,&s)||!next(&s,&idx)||!actor_index(o,s.seat,idx,&other)||!other) return false;
            }
            bool air=false;
            if (!in_air(o,other,&air)) return false;
            if (air) return action(o,actor,MARVEL_ACTION_COMBO_AIR,out); /* native reads actual field again */
        }
        return action(o,actor,MARVEL_ACTION_COMBO_GROUND,out);
    }
    case MARVEL_TEAM_POWER: return action(o,actor,MARVEL_ACTION_POWER,out);
    case MARVEL_TEAM_SPECIAL:
    case MARVEL_TEAM_TEAM_SPECIAL: return action(o,actor,MARVEL_ACTION_SPECIAL,out);
    case MARVEL_TEAM_DEFENSE: return action(o,actor,MARVEL_ACTION_DEFENSE,out);
    case MARVEL_TEAM_LAUNCHER: return action(o,actor,MARVEL_ACTION_LAUNCHER,out);
    case MARVEL_TEAM_DEAD_HERO: /* caller must execute separate rumble/fallback path */
    case MARVEL_TEAM_NONE: /* native asserts for an unrecognized GetSwapAction request */
    default: return false;
    }
}
