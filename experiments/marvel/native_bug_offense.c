#include "native_bug_offense.h"
#include <math.h>

enum { PENDING=4, ROAMING=5, IDLE=7, SEEKING=8, STRAFE=20 };

static bool supported(const MarvelBugOffense *s,const MarvelBugOffenseConfig *cfg)
{
    return s && cfg && cfg->zero_authored_reaction_weights && s->chooser &&
           s->clock && s->ring && s->rng && s->rng->next<=624 &&
           s->foe>0 && s->foe<=MARVEL_RING_OPENING_BUGS;
}
static bool sample(const MarvelBugOffenseOps *o,void *p,MarvelBugOffenseLive *v)
{
    return o && o->read && o->read(p,v) && v->authority && v->grounded_opening_subtype;
}
static bool valid_dt(float dt) { return isfinite(dt) && dt>=0.0f; }
static bool ready(const MarvelBugOffense *s,const MarvelBugOffenseLive *v)
{
    return s->clock->attack_cooldown<=0.0f && !v->ai_cheat_31;
}
static int slot(const MarvelBugOffense *s) { return s->ring->foe[s->foe-1].slot; }
static bool attack_slot(int k) { return k>=0 && k<6; }
static bool valid_slot(int k) { return k>=0 && k<MARVEL_RING_SLOTS; }
static MarvelBugOffenseResult change(const MarvelBugOffenseOps *o,void *p,unsigned state)
{
    return o->change_state && o->change_state(p,state)
        ? MARVEL_BUG_OFFENSE_CHANGED : MARVEL_BUG_OFFENSE_UNSUPPORTED;
}
static bool range(MarvelBugOffense *s,float lower,float upper,float *target)
{
    if (!isfinite(lower)||!isfinite(upper)) return false;
    *target=marvel_game_rng_range_f32(s->rng,lower,upper);
    return true;
}
static void set_check(MarvelBugOffense *s,float value)
{
    s->clock->next_attack_check=value;
    s->chooser->next_check=value;
}
static bool choose(MarvelBugOffense *s,const MarvelBugOffenseOps *o,void *p)
{
    s->chooser->next_check=s->clock->next_attack_check;
    if (!o->ordinary_choose || !o->ordinary_choose(p)) return false;
    s->clock->next_attack_check=s->chooser->next_check;
    return true;
}
static bool request(const MarvelBugOffense *s,const MarvelBugOffenseLive *v)
{
    return ready(s,v) && v->has_target && attack_slot(slot(s)) &&
           marvel_ring_request_token(s->ring,s->foe,v->player_can_be_attacked,false);
}
static MarvelBugOffenseResult select_state(MarvelBugOffense *s,const MarvelBugOffenseOps *o,void *p)
{
    if (!o->clear_current_enemy_attack || !o->clear_current_enemy_attack(p))
        return MARVEL_BUG_OFFENSE_UNSUPPORTED;
    if (s->chooser->selected==MARVEL_BUG_NO_ATTACK) {
        set_check(s,0.0f);
        if (!choose(s,o,p)) return MARVEL_BUG_OFFENSE_UNSUPPORTED;
    }
    if (s->chooser->selected!=MARVEL_BUG_NO_ATTACK) {
        bool started;
        int verdict;
        MarvelBugChoice entry=s->chooser->selected;
        if (!o->target_validation || !o->target_validation(p,entry,&verdict))
            return MARVEL_BUG_OFFENSE_UNSUPPORTED;
        /* IsGoodForTarget returns a rejection enum (zero is accepted).
         * On rejection search a different, valid same-group entry.
         * The owned Attack1/Combo share one group; Jump has none. */
        if (verdict!=0) {
            MarvelBugChoice other=entry==MARVEL_BUG_ATTACK1 ? MARVEL_BUG_ATTACK_COMBO :
                                 entry==MARVEL_BUG_ATTACK_COMBO ? MARVEL_BUG_ATTACK1 :
                                 MARVEL_BUG_NO_ATTACK;
            if (other!=MARVEL_BUG_NO_ATTACK && !o->target_validation(p,other,&verdict))
                return MARVEL_BUG_OFFENSE_UNSUPPORTED;
            s->chooser->selected=other!=MARVEL_BUG_NO_ATTACK && verdict==0
                ? other : MARVEL_BUG_NO_ATTACK;
        }
        if (s->chooser->selected!=MARVEL_BUG_NO_ATTACK) {
            if (!o->start_entry || !o->start_entry(p,s->chooser->selected,&started))
                return MARVEL_BUG_OFFENSE_UNSUPPORTED;
            s->clock->next_attack_check=s->chooser->next_check;
            if (started) return MARVEL_BUG_OFFENSE_STARTED;
        }
        if (s->chooser->selected==MARVEL_BUG_NO_ATTACK) {
            float delay;
            if (!range(s,0.10f,0.30f,&delay)) return MARVEL_BUG_OFFENSE_UNSUPPORTED;
            set_check(s,delay);
        }
    }
    return MARVEL_BUG_OFFENSE_STAY;
}
bool marvel_bug_idle_enter_offense(MarvelBugOffense *s,const MarvelBugOffenseConfig *cfg,
                                  const MarvelBugOffenseOps *o,void *p,unsigned previous,
                                  bool *prefer)
{
    MarvelBugOffenseLive v;
    if (!supported(s,cfg)||!prefer||!sample(o,p,&v)) return false;
    const int64_t wide=(int64_t)cfg->attack_weight+cfg->grab_weight;
    if (wide<INT32_MIN || wide>INT32_MAX) return false;
    const float sum=(float)wide;
    *prefer=sum>0.0f && (float)marvel_game_rng_sample(s->rng)<(float)cfg->grab_weight/sum;
    if ((previous==ROAMING && !range(s,cfg->distance_lo,cfg->distance_hi,&s->distance_timer)) ||
        !range(s,cfg->roam_idle_lo,cfg->roam_idle_hi,&s->roam_idle_timer))
        return false;
    return v.has_started_next_attack_delay || choose(s,o,p);
}
bool marvel_bug_quick_ranged_clock(MarvelBugOffense *s,const MarvelBugOffenseConfig *cfg,
                                   const MarvelBugOffenseOps *o,void *p)
{
    MarvelBugOffenseLive v;
    if (!supported(s,cfg)||!sample(o,p,&v)||!isfinite(cfg->quick_ranged_interval_normal))
        return false;
    if (!v.fsm_has_changed && ready(s,&v) && valid_slot(slot(s)) && v.visible_on_screen &&
        v.has_target && s->clock->quick_ranged_check<=0.0f)
        s->clock->quick_ranged_check=cfg->quick_ranged_interval_normal;
    /* No authored ranged entries: beyond the timer write there is neither
     * weighted selection, nor a token request, nor a transition. */
    return true;
}
MarvelBugOffenseResult marvel_bug_idle_offense(MarvelBugOffense *s,const MarvelBugOffenseConfig *cfg,
                                              const MarvelBugOffenseOps *o,void *p,float dt)
{
    MarvelBugOffenseLive v;
    if (!supported(s,cfg)||!valid_dt(dt)||!sample(o,p,&v)||v.state!=IDLE||
        v.has_started_next_attack_delay) return MARVEL_BUG_OFFENSE_UNSUPPORTED;
    if (s->clock->movement_cooldown>0.0f) return MARVEL_BUG_OFFENSE_STAY;
    if (!v.has_target) return change(o,p,PENDING);
    if (!marvel_bug_quick_ranged_clock(s,cfg,o,p) || !choose(s,o,p) || !o->poll_actual_ring_slot || !o->poll_actual_ring_slot(p,dt) ||
        !sample(o,p,&v)) return MARVEL_BUG_OFFENSE_UNSUPPORTED;
    if (v.can_face_target && fabsf(v.target_world_x-v.self_world_x)>=8.0f &&
        (!o->face_live_target || !o->face_live_target(p))) return MARVEL_BUG_OFFENSE_UNSUPPORTED;

    s->roam_idle_timer-=dt;
    const int k=slot(s);
    if (k<0)
        return s->roam_idle_timer<=0.0f ? change(o,p,ROAMING) : MARVEL_BUG_OFFENSE_STAY;
    if (!valid_slot(k)||!o->set_seek_from_live_slot || !o->set_seek_from_live_slot(p,k) ||
        !sample(o,p,&v)) return MARVEL_BUG_OFFENSE_UNSUPPORTED;
    if (!v.seek_valid) return MARVEL_BUG_OFFENSE_STAY;
    s->distance_timer-=dt;
    if (s->distance_timer<=0.0f && v.reached_close_position && attack_slot(k)) {
        if (ready(s,&v) && s->chooser->selected!=MARVEL_BUG_NO_ATTACK &&
            s->clock->seek_failure<=0.0f && v.on_ground)
            return change(o,p,SEEKING);
        return MARVEL_BUG_OFFENSE_STAY;
    }
    if (s->ring->slots[k].action==1 && !marvel_ring_attack_slot_available(s->ring) &&
        !ready(s,&v))
        return s->roam_idle_timer<=0.0f ? change(o,p,ROAMING) : MARVEL_BUG_OFFENSE_STAY;

    const bool granted=request(s,&v);
    if (s->distance_timer<=0.0f || granted) {
        const float dx=v.self_x-v.seek_x,dy=v.self_y-v.seek_y;
        const bool off_spot=dx*dx+dy*dy>36.0f || !v.is_fully_on_screen;
        const bool close_front=fabsf(v.self_x-v.target_x)<fabsf(v.seek_x-v.target_x) &&
                               fabsf(v.self_y-v.target_y)<12.0f;
        if (off_spot && !close_front) {
            if (granted && !marvel_ring_release_token(s->ring,s->foe,false,v.player_hp,v.player_hp_ratio))
                return MARVEL_BUG_OFFENSE_UNSUPPORTED;
            if ((!v.strictly_waiting_to_seek_again || s->distance_timer<=0.0f) &&
                s->clock->seek_failure<=0.0f) return change(o,p,SEEKING);
            return MARVEL_BUG_OFFENSE_STAY;
        }
        if (!range(s,cfg->distance_lo,cfg->distance_hi,&s->distance_timer))
            return MARVEL_BUG_OFFENSE_UNSUPPORTED;
        if (granted) return select_state(s,o,p);
    }
    bool entered=false;
    if (!o->late_idle_block || !o->late_idle_block(p,dt,&entered))
        return MARVEL_BUG_OFFENSE_UNSUPPORTED;
    if (entered) return MARVEL_BUG_OFFENSE_CHANGED;
    return o->tick_idle_movement && o->tick_idle_movement(p,dt)
        ? MARVEL_BUG_OFFENSE_STAY : MARVEL_BUG_OFFENSE_UNSUPPORTED;
}
MarvelBugOffenseResult marvel_bug_seek_at_destination(MarvelBugOffense *s,const MarvelBugOffenseConfig *cfg,
                                                     const MarvelBugOffenseOps *o,void *p,bool close_attack)
{
    MarvelBugOffenseLive v;
    if (!supported(s,cfg)||!sample(o,p,&v)) return MARVEL_BUG_OFFENSE_UNSUPPORTED;
    if (!v.should_try_at_destination || close_attack || v.state==STRAFE || !request(s,&v))
        return MARVEL_BUG_OFFENSE_STAY;
    return select_state(s,o,p);
}
MarvelBugOffenseResult marvel_bug_seek_result(MarvelBugOffense *s,const MarvelBugOffenseConfig *cfg,
                                            const MarvelBugOffenseOps *o,void *p,unsigned result,
                                            bool (*apply_initial_cooldown)(void *))
{
    if (!supported(s,cfg)||!o||result>3) return MARVEL_BUG_OFFENSE_UNSUPPORTED;
    if (result==3) return MARVEL_BUG_OFFENSE_CHANGED;
    if (result==1) {
        set_check(s,0.0f);
        s->clock->seek_failure=0.20f;
        return change(o,p,IDLE);
    }
    if (result==2) return change(o,p,IDLE);
    if (s->clock->has_roam_during_attack && s->clock->roam_during_attack<0.0f) {
        s->clock->has_roam_during_attack=false;
        if (!apply_initial_cooldown || !apply_initial_cooldown(p))
            return MARVEL_BUG_OFFENSE_UNSUPPORTED;
        return change(o,p,ROAMING);
    }
    return MARVEL_BUG_OFFENSE_STAY;
}
bool marvel_bug_roam_enter_offense(MarvelBugOffense *s,const MarvelBugOffenseConfig *cfg)
{
    return supported(s,cfg) && range(s,cfg->roam_busy_lo,cfg->roam_busy_hi,&s->roam_busy_timer);
}
bool marvel_bug_roam_tick_clock(MarvelBugOffense *s,float dt)
{
    if (!s||!valid_dt(dt)) return false;
    s->roam_busy_timer-=dt;
    return true;
}
bool marvel_bug_roam_try_seek(MarvelBugOffense *s,const MarvelBugOffenseConfig *cfg,
                             const MarvelBugOffenseOps *o,void *p,bool *wants_seek)
{
    MarvelBugOffenseLive v;
    if (!supported(s,cfg)||!wants_seek||!sample(o,p,&v)||v.state!=ROAMING||
        !v.has_target||!v.ready_to_find_target||!valid_slot(slot(s)))
        return false;
    *wants_seek=marvel_ring_attack_slot_available(s->ring) && ready(s,&v) &&
                s->roam_busy_timer<=0.0f;
    return true;
}
MarvelBugOffenseResult marvel_bug_roam_result(MarvelBugOffense *s,const MarvelBugOffenseConfig *cfg,
                                            const MarvelBugOffenseOps *o,void *p,unsigned result)
{
    if (!supported(s,cfg)||!o||(result!=0&&result!=2&&result!=3))
        return MARVEL_BUG_OFFENSE_UNSUPPORTED;
    if (result==3 && s->chooser->selected!=MARVEL_BUG_NO_ATTACK) {
        if (!range(s,cfg->roam_during_attack_lo,cfg->roam_during_attack_hi,
                   &s->clock->roam_during_attack)) return MARVEL_BUG_OFFENSE_UNSUPPORTED;
        s->clock->has_roam_during_attack=true;
        return change(o,p,SEEKING);
    }
    if (result==2 || result==3) return change(o,p,IDLE);
    return MARVEL_BUG_OFFENSE_STAY;
}
