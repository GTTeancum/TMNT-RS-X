#include "marvel_attack_compat.h"

#include <math.h>

MarvelAttackStartPolicy marvel_attack_start_policy(bool keep_antic,bool keep_combo,
        bool from_combo,bool hard_stop,bool vertical_antic)
{
    return (MarvelAttackStartPolicy){
        .stop_planar_max=!keep_antic&&!(keep_combo&&from_combo),
        .hard_stop_planar=hard_stop,.apply_authored_vertical_antic=vertical_antic,
        .commit_before_play=true
    };
}

MarvelAttackClipEnd marvel_attack_clip_end(unsigned phase,bool is_start,bool is_loop,
        bool is_recovery,bool loop_exists,bool recovery_exists)
{
    if (is_start||phase==1) return loop_exists?MARVEL_ATTACK_CLIP_START_LOOP:MARVEL_ATTACK_CLIP_FINISH;
    if (phase==3&&is_loop&&!recovery_exists) return MARVEL_ATTACK_CLIP_FINISH;
    return is_recovery?MARVEL_ATTACK_CLIP_FINISH:MARVEL_ATTACK_CLIP_WAIT;
}

bool marvel_attack_ground_homing(float old_clip_full_duration,float *seconds)
{
    if (!seconds||!isfinite(old_clip_full_duration)||old_clip_full_duration<=0.0f) return false;
    *seconds=old_clip_full_duration;
    return true;
}

bool marvel_player_attack_notice(const MarvelAttackNoticeSink *o,MarvelAttackIdentity sender,
                                 MarvelAttackIdentity exact_attack_argument)
{
    if (!o||!sender||!o->broadcast_player_started) return false;
    const MarvelPlayerAttackNotice message={sender,exact_attack_argument};
    return o->broadcast_player_started(o->ctx,&message);
}

bool marvel_attack_preventive_listener(const MarvelPreventiveListenerOps *o,MarvelAttackIdentity recipient,
                                      const MarvelPlayerAttackNotice *m)
{
    if (!o||!recipient||!m||!m->sender||!o->read_target_gate||!o->set_previous_projectile)
        return false;
    MarvelAttackIdentity target=0;
    bool gate=false;
    if (!o->read_target_gate(o->ctx,recipient,&target,&gate)) return false;
    if (target!=m->sender||!gate) return true; /* source returns without touching projectile history */

    bool resolved=false,blockable=false,projectile=false;
    if (m->attack&&(!o->read_authored_cast||!o->read_authored_cast(o->ctx,m->attack,&resolved,&blockable,&projectile)))
        return false;
    if (resolved&&!blockable&&
        (!o->can_block_unblockable||!o->can_block_unblockable(o->ctx,recipient,&blockable))) return false;
    if (!resolved||!blockable) return o->set_previous_projectile(o->ctx,recipient,false);

    /* One draw for all admitted attacks, including a first projectile
     * where previous attack was not a projectile, or a CanBlock rejection. */
    double draw;
    if (!o->draw_global||!o->draw_global(o->ctx,&draw)||!isfinite(draw)) return false;
    bool eligible=true;
    if (projectile&&(!o->read_previous_projectile||!o->read_previous_projectile(o->ctx,recipient,&eligible)))
        return false;
    if (eligible) {
        float chance;
        if (!o->read_chance||!o->read_chance(o->ctx,recipient,projectile,&chance)||!isfinite(chance))
            return false;
        if (draw<(double)chance) {
            if (!o->read_native_can_block||!o->read_native_can_block(o->ctx,recipient,&eligible)) return false;
            if (eligible&&!projectile) {
                float position2d_distance;
                int max_distance;
                if (!o->read_position2d_distance||
                    !o->read_position2d_distance(o->ctx,recipient,m->sender,&position2d_distance)||
                    !isfinite(position2d_distance)||!o->read_max_distance||
                    !o->read_max_distance(o->ctx,recipient,&max_distance))
                    return false;
                eligible=position2d_distance<(float)max_distance;
            }
            if (eligible&&
                (!o->face||!o->face(o->ctx,recipient,m->sender)||!o->change_to_block||
                 !o->change_to_block(o->ctx,recipient)||!o->send_self_block_notice||
                 !o->send_self_block_notice(o->ctx,recipient,m->sender)))
                return false;
        }
    }
    return o->set_previous_projectile(o->ctx,recipient,projectile);
}
