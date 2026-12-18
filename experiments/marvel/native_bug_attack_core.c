#include "native_bug_attack_core.h"
#include <math.h>

static bool supported(const MarvelBugStrikeSpec *a)
{
    if (!a || !a->original_attack || !a->known_only_normal || a->vertical_antic ||
        a->vertical_delivery || a->projectile_count || a->homing_length!=0.0f ||
        a->homing_radius!=0.0f || !a->start.size) return false;
    if (a->kind==MARVEL_BUG_STRIKE_JUMP)
        return a->loop.size && a->recovery.size && a->loop_setting==2 &&
               isfinite(a->authored_loop_seconds);
    return (a->kind==MARVEL_BUG_STRIKE_ATTACK1||a->kind==MARVEL_BUG_STRIKE_ATTACK3) &&
           !a->loop.size && !a->recovery.size && a->loop_setting==0;
}

static bool validate_clip(const MarvelStockAnimCatalog *c,MarvelCookedBytes name,int32_t *id)
{
    if (!name.size) return true;
    MarvelCookedClip clip;
    if (!marvel_stock_animation_lookup(c,name,id) || *id<0 ||
        !marvel_stock_animation_clip(c,*id,&clip)) return false;
    for (int32_t i=0;(size_t)i<clip.frame_count;++i) {
        MarvelStockAnimFrame frame;
        if (!marvel_stock_animation_clock_frame(c,*id,i,&frame)) return false;
        for (size_t j=0;j<frame.message_count;++j)
            if (frame.messages[j].kind!=MARVEL_COOKED_FRAME_SOUND) return false;
    }
    return true;
}

bool marvel_bug_strike_validate_catalog(const MarvelStockAnimCatalog *c,const MarvelBugStrikeSpec *a)
{
    int32_t id;
    return c && supported(a) && validate_clip(c,a->start,&id) &&
           validate_clip(c,a->loop,&id) && validate_clip(c,a->recovery,&id);
}

bool marvel_bug_character_start(MarvelBugAttackCore *s,const MarvelBugAttackCoreOps *o,void *p,
                                const MarvelStockAnimCatalog *c,const MarvelBugStrikeSpec *a,
                                MarvelBugAttackStartObservation v)
{
    if (!s||!o||!v.known_opening||!v.local_authority||!v.damage_authority||
        v.data_index!=0||v.starting_phase!=1) return false;
    if (!a) return true; /* Stock StartAttack(null) is a no-op. */
    if (!c||!supported(a)||!o->read_in_air||!o->generate_damage_info||
        !o->reset_mirrored_pushback||!o->play_enemy_attack)
        return false;
    if (!a->keep_antic_speed && !(a->keep_combo_speed && v.from_combo) &&
        (!o->clear_xy_speed_cap || !o->clear_xy_speed_cap(p))) return false;
    if (a->hard_stop && (!o->clear_xy_speed || !o->clear_xy_speed(p))) return false;

    ++s->alternate_counter;
    s->started_moving=v.moving;
    if (!o->read_in_air(p,&s->started_airborne)) return false;
    s->shot_index=0;
    /* Original moving bit is zero; airy and even-counter flags still have
     * no alternative art on the exact three owned records. Resolving
     * settings is separate from starting/replaying the selected art. */
    s->loop_timer_present=a->loop_setting==2;
    s->loop_timer=a->authored_loop_seconds;
    if (!o->generate_damage_info(p,a->original_attack)) return false;
    s->damage_info_present=true;
    /* SetupHomingTarget immediately returns false for zero length/radius,
     * including when the normal BaseStateAttack supplies homing=true. */
    if (!o->reset_mirrored_pushback(p)) return false;
    s->phase=v.starting_phase;
    s->current_attack=a->original_attack;
    s->attack_armor=true;
    int32_t id;
    if (!marvel_stock_animation_lookup(c,a->start,&id) || id<0) return false;
    return o->play_enemy_attack(p,a->original_attack,a->start,id);
}

bool marvel_bug_character_stop(MarvelBugAttackCore *s,const MarvelBugAttackCoreOps *o,void *p,
                               bool continuing,bool keep_packet_data)
{
    if (!s||!o) return false;
    if (keep_packet_data) return true;
    if (!continuing) s->current_attack=0;
    if (s->damage_info_present && (!o->reset_damage_info||!o->reset_damage_info(p)))
        return false;
    s->damage_info_present=false;
    s->phase=0;
    s->loop_timer_present=false;
    s->loop_timer=0.0f;
    if (!o->clear_attack_homing||!o->clear_attack_homing(p)) return false;
    s->shot_index=0;
    s->attack_armor=true;
    return true;
}

bool marvel_bug_combo_finish(const MarvelBugComboClockOps *o,void *p,MarvelBugComboClockView v)
{
    if (!o||!o->finish_terminal||!v.local_authority||!v.ordinary_opening) return false;
    if (!v.actual_combo_entry||v.step>=2) return o->finish_terminal(p);
    if (!isfinite(v.authored_post_recovery_delay)||!isfinite(v.movement_cooldown)||
        !o->set_movement_cooldown||
        !o->set_movement_cooldown(p,fmaxf(v.movement_cooldown,v.authored_post_recovery_delay)))
        return false;
    if (!v.has_required_slot) return o->finish_terminal(p);
    unsigned n=v.step+1;
    MarvelBugComboSample body;
    if (!o->set_next_step||!o->set_next_step(p,n) || !o->read_projected_combo ||
        !o->read_projected_combo(p,n,&body)) return false;
    MarvelBugComboGate gate=marvel_bug_combo_geometry(body);
    if (gate==MARVEL_COMBO_UNSUPPORTED) return false;
    if (gate==MARVEL_COMBO_END) return o->finish_terminal(p);
    if (gate==MARVEL_COMBO_LUNGE&&(!o->apply_source_lunge||!o->apply_source_lunge(p)))
        return false;
    return o->set_actual_attack_handle&&o->set_actual_attack_handle(p,n)&&
           o->change_to_actual_melee&&o->change_to_actual_melee(p);
}
