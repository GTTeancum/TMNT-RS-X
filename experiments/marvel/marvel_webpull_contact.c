#include "marvel_webpull_contact.h"

#include <limits.h>
#include <math.h>

static bool owner(const MarvelWebPullContactOps *o,MarvelWebPullContact c,MarvelWebIdentity *x)
{
    return o->read_box_owner&&o->read_box_owner(o->ctx,c.enemy,c.box_index,x)&&*x;
}

bool marvel_webpull_contact(const MarvelWebPullContactOps *o,MarvelWebPullContact c,bool commit,
                             MarvelWebPullOutcome *out)
{
    if (!out) return false;
    *out=MARVEL_WEB_NO_CONTACT;
    if (!c.has_authority||!c.enemy_active||c.enemy_dead||!c.visible||!c.on_ground||
        c.virtual_ignore_web_pull||!c.facing_box_owner||!c.rect_intersects||!c.depth_intersects)
        return true;
    if (!commit) {*out=MARVEL_WEB_PROBE_HIT;return true;}
    if (!o||!c.attacker||!c.enemy||!o->read_world_x||!o->sound) return false;

    MarvelWebIdentity box_owner=0;
    float target_x,player_x;
    if (!owner(o,c,&box_owner)||!o->read_world_x(o->ctx,box_owner,&target_x)||
        !o->read_world_x(o->ctx,c.attacker,&player_x)) return false;
    const float dist=fabsf(target_x-player_x);
    if (!isfinite(dist)||(double)dist>INT32_MAX) return false;
    const int64_t reel=(int64_t)(int32_t)dist-c.authored_in_front_offset;
    if (reel>INT32_MAX||!o->refresh_reel_visual||
        !o->refresh_reel_visual(o->ctx,c.attacker,reel>0?(int32_t)reel:0))
        return false;

    bool grabbable=false;
    if (!o->can_currently_be_grabbed||!o->can_currently_be_grabbed(o->ctx,c.enemy,&grabbable))
        return false;
    unsigned fx_kind=0;
    if (grabbable) {
        /* Capture acts on the Enemy body, even if the matched box's FX/face
         * owner is another object. No direct hurt/instant damage here. */
        if (!o->sound(o->ctx,c.attacker,MARVEL_WEB_SOUND_GRAB_START)||
            !o->set_grab_link||!o->set_grab_link(o->ctx,c.attacker,c.enemy)||
            !o->mark_replicate_grab_target||!o->mark_replicate_grab_target(o->ctx,c.attacker)||
            !o->publish_capture_134||!o->publish_capture_134(o->ctx,c.attacker,c.enemy)||
            !o->enter_native_pull_state||!o->enter_native_pull_state(o->ctx,c.attacker))
            return false;
    } else {
        if (!o->clear_rope_distortion||!o->clear_rope_distortion(o->ctx,c.attacker)||
            !owner(o,c,&box_owner)||!o->begin_virtual_graze_return||
            !o->begin_virtual_graze_return(o->ctx,c.attacker,box_owner))
            return false;
        MarvelWebIdentity origin=c.enemy;
        if (o->graze_origin==MARVEL_WEB_ORIGIN_BOX_OWNER) {
            if (!owner(o,c,&origin)) return false;
        } else if (o->graze_origin!=MARVEL_WEB_ORIGIN_ENEMY_BODY) return false;
        MarvelWebNativeAttackResult result={0};
        if (!o->apply_authored_graze||!o->apply_authored_graze(o->ctx,c.attacker,c.enemy,c.box_index,origin,&result))
            return false;
        const bool hit=result.present&&result.did_damage;
        /* Verified binary polarity, despite the sound identifiers. */
        if (!o->sound(o->ctx,c.attacker,hit?MARVEL_WEB_SOUND_DEFLECTED:MARVEL_WEB_SOUND_GRAZED))
            return false;
        fx_kind=hit?0u:4u;
    }
    if (!o->sound(o->ctx,c.attacker,MARVEL_WEB_SOUND_GENERAL_HIT)||!o->start_freeze||
        !o->start_freeze(o->ctx,c.attacker,0.1f,false)||!owner(o,c,&box_owner))
        return false;
    bool is_character=false;
    if (!o->is_character||!o->is_character(o->ctx,box_owner,&is_character)) return false;
    if (is_character&&(!o->start_freeze(o->ctx,box_owner,0.1f,false)||!o->start_block_shake||
                       !o->start_block_shake(o->ctx,box_owner))) return false;
    bool facing=false;
    if (!owner(o,c,&box_owner)||!o->read_world_x(o->ctx,box_owner,&target_x)||!isfinite(target_x)||
        !o->facing_right||!o->facing_right(o->ctx,c.attacker,&facing)||!o->spawn_visual_hit)
        return false;
    const float center_x=target_x-(facing?1.0f:-1.0f)*(float)c.authored_in_front_offset;
    if (!isfinite(center_x)||!o->spawn_visual_hit(o->ctx,c.attacker,box_owner,fx_kind,center_x,c.grab_rect_center_y))
        return false;
    *out=grabbable?MARVEL_WEB_CAPTURE:MARVEL_WEB_GRAZE;
    return true;
}
