#include "cooked_stage01_actions.h"

#include <string.h>

#define PS "ParisSerializer."
typedef struct Read {
    MarvelCookedReader r;
    MarvelCookedActionIssue *issue;
    MarvelCookedActionResult status;
} Read;

static bool fail(Read *s, MarvelCookedActionResult why,size_t at,MarvelCookedBytes unsupported)
{
    if (s->status==MARVEL_COOKED_ACTION_OK) {
        s->status=why;
        if (s->issue) {
            s->issue->at=at;
            s->issue->unsupported_tag=unsupported;
        }
    }
    return false;
}
static bool malformed(Read *s)
{
    return fail(s,MARVEL_COOKED_ACTION_MALFORMED,s->r.at,(MarvelCookedBytes){0});
}
static bool deliver(Read *s,bool accepted)
{
    return accepted || fail(s,MARVEL_COOKED_ACTION_SINK_REJECTED,s->r.at,(MarvelCookedBytes){0});
}
static bool bits(Read *s,size_t n,uint8_t *p)
{
    MarvelCookedBytes b;
    if (!marvel_cooked_read_bytes(&s->r,n,&b)) return malformed(s);
    memcpy(p,b.data,n);
    return true;
}
static bool string(Read *s,MarvelCookedBytes *v)
{
    return marvel_cooked_string(&s->r,v)||malformed(s);
}
static bool flag(Read *s,bool *v)
{
    return marvel_cooked_flag(&s->r,v)||malformed(s);
}
static bool scalar(Read *s,float *v)
{
    return marvel_cooked_f32(&s->r,v)||malformed(s);
}
static bool scalars(Read *s,float *v,size_t n)
{
    for(size_t i=0;i<n;++i) if(!scalar(s,v+i)) return false;
    return true;
}
static bool i32(Read *s,int32_t *v)
{
    return marvel_cooked_i32(&s->r,v)||malformed(s);
}
static bool guid(Read *s,MarvelCookedGuid *v)
{
    return marvel_cooked_guid(&s->r,v)||malformed(s);
}
static size_t read_count(Read *s,size_t minimum)
{
    int32_t n;
    if (!i32(s,&n)) return 0;
    if (n<0 || (size_t)n>(s->r.bytes.size-s->r.at)/minimum) {
        malformed(s);
        return 0;
    }
    return (size_t)n;
}
static bool expected(Read *s,const char *type)
{
    MarvelCookedBytes tag;
    size_t at=s->r.at;
    if(!string(s,&tag)) return false;
    return marvel_cooked_string_equals(tag,type) ||
           fail(s,MARVEL_COOKED_ACTION_UNSUPPORTED_TAG,at,tag);
}
static bool typed_text(Read *s,const char *type,MarvelCookedBytes *v)
{
    return expected(s,type)&&string(s,v);
}
static bool typed_attack(Read *s,MarvelCookedGuid v[2])
{
    return expected(s,PS "AttackIDReadWriter")&&guid(s,v)&&guid(s,v+1);
}
static bool type_index(Read *s,const char *const *names,size_t n,size_t *index)
{
    size_t at=s->r.at;
    MarvelCookedBytes type;
    if (!string(s,&type)) return false;
    for (size_t i=0;i<n;++i) {
        if(marvel_cooked_string_equals(type,names[i])) {
            *index=i;
            return true;
        }
    }
    return fail(s,MARVEL_COOKED_ACTION_UNSUPPORTED_TAG,at,type);
}

static bool read_cast(Read *s,MarvelCookedCutsceneCast *out)
{
    static const char *const kinds[]={PS "GameObjectCutsceneCastReadWriter",PS "PlayerCastReadWriter",
                                     PS "AnimationCutsceneCastReadWriter"};
    size_t index;
    if(!type_index(s,kinds,sizeof kinds/sizeof kinds[0],&index)) return false;
    out->kind=(MarvelCookedCutsceneCastType)index;
    if (!guid(s,&out->id)||!string(s,&out->name)||!flag(s,&out->start_visible)||
        !scalar(s,&out->alpha)||!string(s,&out->animation_set)||!flag(s,&out->horizontal_flipped)||
        !scalars(s,out->initial_position,3))
        return false;
    if (out->kind==MARVEL_COOKED_CAST_ANIMATION)
        return scalars(s,out->position,3)&&flag(s,&out->render_flash_texture)&&
               typed_text(s,PS "AnimationIDReadWriter",&out->start_animation)&&flag(s,&out->start_horizontal_flipped);
    if (!flag(s,&out->visible)||!scalars(s,out->position,3)||
        !string(s,&out->start_animation)||!flag(s,&out->start_horizontal_flipped)||
        !scalars(s,out->start_position,3)||!string(s,&out->texture_path))
        return false;
    return out->kind==MARVEL_COOKED_CAST_PLAYER ? bits(s,1,&out->player_id) : string(s,&out->game_object_name);
}

static bool cutscene_action(Read *s,MarvelCookedCutsceneAction *a)
{
    static const char *const kinds[]={
        PS "SpawnPlayerCutsceneActionReadWriter", PS "EasingTranslationActionReadWriter",
        PS "FollowPathActionReadWriter", PS "TeleportCutsceneActionReadWriter",
        PS "WaitCutsceneActionReadWriter", PS "SetActiveCutsceneActionReadWriter",
        PS "SetVisibilityCutsceneActionReadWriter", PS "PlaySFXCutsceneActionReadWriter",
        PS "PlayAnimationCutsceneActionReadWriter", PS "PlayVoiceOverOnCharacterFromListReadWriter",
        PS "AlphaFadeCutsceneActionReadWriter", PS "ColorFadeCutsceneActionReadWriter",
        PS "PlayMusicCutsceneActionReadWriter", PS "ScreenFadeCutsceneActionReadWriter",
        PS "SetAlphaCutsceneActionReadWriter", PS "SetAnimColorCutsceneActionReadWriter"
    };
    size_t index;
    if (!type_index(s,kinds,sizeof kinds/sizeof kinds[0],&index)||
        !guid(s,&a->base_cast)||!flag(s,&a->blocking))
        return false;
    a->kind=(MarvelCookedCutsceneActionType)index;
    switch (a->kind) {
    case MARVEL_COOKED_CUT_SPAWN_PLAYER:
        return guid(s,&a->u.place.target_cast)&&scalars(s,a->u.place.position,3);
    case MARVEL_COOKED_CUT_TRANSLATE:
        return scalar(s,&a->u.translation.duration)&&i32(s,&a->u.translation.ease_direction)&&
               i32(s,&a->u.translation.ease_type)&&scalars(s,a->u.translation.position,3)&&
               guid(s,&a->u.translation.target_cast);
    case MARVEL_COOKED_CUT_FOLLOW_PATH:
        return scalar(s,&a->u.path.duration)&&i32(s,&a->u.path.ease_direction)&&
               i32(s,&a->u.path.ease_type)&&guid(s,&a->u.path.target_cast);
    case MARVEL_COOKED_CUT_TELEPORT:
        return scalars(s,a->u.place.position,3)&&guid(s,&a->u.place.target_cast);
    case MARVEL_COOKED_CUT_WAIT: return scalar(s,&a->u.duration);
    case MARVEL_COOKED_CUT_SET_ACTIVE:
    case MARVEL_COOKED_CUT_SET_VISIBLE: return flag(s,&a->u.flag);
    case MARVEL_COOKED_CUT_PLAY_SFX: return typed_text(s,PS "SoundIDReadWriter",&a->u.sound);
    case MARVEL_COOKED_CUT_PLAY_ANIMATION:
        return typed_text(s,PS "AnimationIDReadWriter",&a->u.animation.id)&&
               string(s,&a->u.animation.fallback_name)&&guid(s,&a->u.animation.animation_cast)&&
               i32(s,&a->u.animation.loop);
    case MARVEL_COOKED_CUT_VO_FROM_LIST:
        if(!flag(s,&a->u.voices.needs_alive)) return false;
        a->u.voices.count=read_count(s,5);
        return s->status==MARVEL_COOKED_ACTION_OK;
    case MARVEL_COOKED_CUT_ALPHA_FADE:
        return i32(s,&a->u.fade.mode)&&scalar(s,&a->u.fade.duration);
    case MARVEL_COOKED_CUT_COLOR_FADE:
        return scalar(s,&a->u.fade.duration)&&bits(s,4,a->u.fade.rgba);
    case MARVEL_COOKED_CUT_PLAY_MUSIC:
        return flag(s,&a->u.music.loop)&&typed_text(s,PS "MusicIDReadWriter",&a->u.music.id);
    case MARVEL_COOKED_CUT_SCREEN_FADE:
        return scalar(s,&a->u.fade.duration)&&bits(s,4,a->u.fade.rgba)&&i32(s,&a->u.fade.mode);
    case MARVEL_COOKED_CUT_SET_ALPHA: return scalar(s,&a->u.alpha);
    case MARVEL_COOKED_CUT_SET_ANIM_COLOR: return bits(s,4,a->u.rgba);
    }
    return malformed(s);
}

MarvelCookedActionResult marvel_cooked_cutscene_read(MarvelCookedBytes b,const MarvelCookedCutsceneOps *o,
                                                    MarvelCookedActionIssue *issue)
{
    Read s={{b,0},issue,MARVEL_COOKED_ACTION_OK};
    bool ready;
    if(issue) *issue=(MarvelCookedActionIssue){0};
    if(!b.data||!o||!o->cast||!o->chapter_start||!o->action||!o->voice||!o->chapter_end||!o->finish) {
        malformed(&s); return s.status;
    }
    if(!expected(&s,PS "CutsceneReadWriter")) return s.status;
    size_t cast_count=read_count(&s,1);
    if(s.status!=MARVEL_COOKED_ACTION_OK) return s.status;
    for(size_t c=0;c<cast_count;++c) {
        MarvelCookedCutsceneCast k={0};
        if(!read_cast(&s,&k)||!deliver(&s,o->cast(o->ctx,c,&k))) return s.status;
    }
    size_t chapters=read_count(&s,5);
    if(s.status!=MARVEL_COOKED_ACTION_OK) return s.status;
    for(size_t c=0;c<chapters;++c) {
        size_t actions=read_count(&s,2);
        if(s.status!=MARVEL_COOKED_ACTION_OK||!deliver(&s,o->chapter_start(o->ctx,c,actions))) return s.status;
        for(size_t i=0;i<actions;++i) {
            MarvelCookedCutsceneAction a={0};
            if(!cutscene_action(&s,&a)||!deliver(&s,o->action(o->ctx,c,i,&a))) return s.status;
            if(a.kind==MARVEL_COOKED_CUT_VO_FROM_LIST)
                for(size_t k=0;k<a.u.voices.count;++k) {
                    MarvelCookedVoice voice={0};
                    if(!expected(&s,PS "CharacterVOInfoReadWriter")||
                       !typed_text(&s,PS "CharacterIDReadWriter",&voice.character)||
                       !typed_text(&s,PS "SoundIDReadWriter",&voice.sound)||
                       !deliver(&s,o->voice(o->ctx,c,i,k,&voice))) return s.status;
                }
        }
        MarvelCookedBytes name;
        if(!string(&s,&name)||!deliver(&s,o->chapter_end(o->ctx,c,name))) return s.status;
    }
    if(!flag(&s,&ready)) return s.status;
    if(s.r.at!=b.size) { malformed(&s); return s.status; }
    deliver(&s,o->finish(o->ctx,ready));
    return s.status;
}

static bool spawn_action(Read *s,MarvelCookedSpawnAction *a)
{
    static const char *const kinds[]={
        PS "SpawnTriggerActionReadWriter", PS "OverrideRenderPrioritySpawnActionReadWriter",
        PS "SpawnDisablePhysicsReadWriter", PS "SpawnEnablePhysicsReadWriter",
        PS "SpawnInvulnerabilityActionReadWriter", PS "SetPositionSpawnActionReadWriter",
        PS "AnimationSetRandomFrameSpawnActionReadWriter", PS "FallFromDropPositionSpawnActionReadWriter",
        PS "AttackSpawnActionReadWriter", PS "PlayAnimationSpawnActionReadWriter",
        PS "PlayCustomSpawnAnimationSpawnActionReadWriter", PS "SetAnimationSpeedSpawnActionReadWriter",
        PS "PauseAnimationSpawnActionReadWriter", PS "ResumeAnimationSpawnActionReadWriter",
        PS "WaitTimeSpawnActionReadWriter", PS "WaitAnimationSpawnActionReadWriter",
        PS "SetVisibilitySpawnActionReadWriter", PS "SetShadowVisibilitySpawnActionReadWriter",
        PS "FacePlayersSpawnActionReadWriter", PS "JumpToPositionSpawnActionReadWriter",
        PS "WaitForJumpToFinishActionReadWriter", PS "RunInSpawnActionReadWriter",
        PS "CameraShakeSpawnActionReadWriter", PS "ColorShiftSpawnActionReadWriter",
        PS "DropAttackAnticSpawnActionReadWriter", PS "DropAttackSpawnActionReadWriter"
    };
    size_t index;
    if(!type_index(s,kinds,sizeof kinds/sizeof kinds[0],&index)) return false;
    a->kind=(MarvelCookedSpawnActionType)index;
    switch(a->kind) {
    case MARVEL_COOKED_SPAWN_TRIGGER: case MARVEL_COOKED_SPAWN_DISABLE_PHYSICS:
    case MARVEL_COOKED_SPAWN_ENABLE_PHYSICS: case MARVEL_COOKED_SPAWN_RANDOM_FRAME:
    case MARVEL_COOKED_SPAWN_DROP: case MARVEL_COOKED_SPAWN_PLAY_CUSTOM_ANIMATION:
    case MARVEL_COOKED_SPAWN_PAUSE_ANIMATION: case MARVEL_COOKED_SPAWN_RESUME_ANIMATION:
    case MARVEL_COOKED_SPAWN_WAIT_ANIMATION: case MARVEL_COOKED_SPAWN_FACE_PLAYERS:
    case MARVEL_COOKED_SPAWN_WAIT_JUMP:
        return true; /* concrete and base readers consume no parameters */
    case MARVEL_COOKED_SPAWN_PRIORITY:
        return typed_text(s,PS "RenderPriorityIDReadWriter",&a->u.text);
    case MARVEL_COOKED_SPAWN_PLAY_ANIMATION: return string(s,&a->u.text);
    case MARVEL_COOKED_SPAWN_INVULNERABILITY: case MARVEL_COOKED_SPAWN_ANIMATION_SPEED:
    case MARVEL_COOKED_SPAWN_WAIT_TIME:
        return scalar(s,&a->u.number);
    case MARVEL_COOKED_SPAWN_SET_POSITION: return scalars(s,a->u.offset,3);
    case MARVEL_COOKED_SPAWN_ATTACK:
        return scalar(s,&a->u.attack.additional_offset)&&flag(s,&a->u.attack.align_with_target)&&
               i32(s,&a->u.attack.position_mode)&&scalars(s,a->u.attack.offset,3);
    case MARVEL_COOKED_SPAWN_VISIBILITY:
        return flag(s,&a->u.visibility.apply_to_shadow)&&flag(s,&a->u.visibility.visible);
    case MARVEL_COOKED_SPAWN_SHADOW_VISIBILITY:
        return flag(s,&a->u.flag);
    case MARVEL_COOKED_SPAWN_JUMP:
        return scalar(s,&a->u.jump.horizontal)&&scalar(s,&a->u.jump.vertical)&&
               flag(s,&a->u.jump.end_at_peak)&&scalar(s,&a->u.jump.speed);
    case MARVEL_COOKED_SPAWN_RUNIN:
        return string(s,&a->u.run.animation_override)&&flag(s,&a->u.run.fly_in_from_top)&&
               flag(s,&a->u.run.force_walk_speed)&&scalar(s,&a->u.run.gravity_acceleration)&&
               scalar(s,&a->u.run.gravity_max_speed)&&flag(s,&a->u.run.is_fly_in)&&
               flag(s,&a->u.run.is_landing)&&flag(s,&a->u.run.is_walk)&&
               scalar(s,&a->u.run.offscreen_distance)&&scalar(s,&a->u.run.distance);
    case MARVEL_COOKED_SPAWN_SHAKE:
        return flag(s,&a->u.shake.can_rumble)&&scalar(s,&a->u.shake.playback_duration)&&
               scalar(s,&a->u.shake.delay_initial)&&scalar(s,&a->u.shake.delay_repeat)&&
               scalar(s,&a->u.shake.duration)&&scalars(s,a->u.shake.intensity,2);
    case MARVEL_COOKED_SPAWN_COLOR_SHIFT:
        if(!flag(s,&a->u.color_shift.fire_and_forget)||!scalar(s,&a->u.color_shift.frame_interval)||
           !i32(s,&a->u.color_shift.mode)) return false;
        a->u.color_shift.count=read_count(s,8);
        return s->status==MARVEL_COOKED_ACTION_OK;
    case MARVEL_COOKED_SPAWN_DROP_ATTACK_ANTIC:
        return scalar(s,&a->u.drop_antic.duration)&&scalar(s,&a->u.drop_antic.fx_duration)&&
               string(s,&a->u.drop_antic.ground_fx)&&scalars(s,a->u.drop_antic.target_area,2);
    case MARVEL_COOKED_SPAWN_DROP_ATTACK:
        return flag(s,&a->u.drop_attack.despawn_on_impact)&&string(s,&a->u.drop_attack.actor)&&
               typed_attack(s,a->u.drop_attack.drop_attack)&&typed_attack(s,a->u.drop_attack.impact_attack)&&
               scalar(s,&a->u.drop_attack.impact_radius)&&scalar(s,&a->u.drop_attack.speed);
    }
    return malformed(s);
}

MarvelCookedActionResult marvel_cooked_spawn_sequences_read(MarvelCookedBytes b,const MarvelCookedSpawnSequenceOps *o,
                                                           MarvelCookedActionIssue *issue)
{
    Read s={{b,0},issue,MARVEL_COOKED_ACTION_OK};
    if(issue) *issue=(MarvelCookedActionIssue){0};
    if(!b.data||!o||!o->sequence_start||!o->action||!o->color_step||!o->sequence_end||!o->finish) {
        malformed(&s); return s.status;
    }
    if(!expected(&s,PS "SpawnSequenceListReadWriter")) return s.status;
    size_t sequences=read_count(&s,7);
    if(s.status!=MARVEL_COOKED_ACTION_OK) return s.status;
    for(size_t q=0;q<sequences;++q) {
        if(!expected(&s,PS "SpawnSequenceReadWriter")) return s.status;
        size_t actions=read_count(&s,1);
        if(s.status!=MARVEL_COOKED_ACTION_OK||!deliver(&s,o->sequence_start(o->ctx,q,actions))) return s.status;
        for(size_t i=0;i<actions;++i) {
            MarvelCookedSpawnAction a={0};
            if(!spawn_action(&s,&a)||!deliver(&s,o->action(o->ctx,q,i,&a))) return s.status;
            if(a.kind==MARVEL_COOKED_SPAWN_COLOR_SHIFT)
                for(size_t k=0;k<a.u.color_shift.count;++k) {
                    MarvelCookedColorShiftStep t;
                    if(!bits(&s,4,t.rgba)||!scalar(&s,&t.duration)||
                       !deliver(&s,o->color_step(o->ctx,q,i,k,&t))) return s.status;
                }
        }
        MarvelCookedGuid id;
        MarvelCookedBytes name;
        if(!guid(&s,&id)||!string(&s,&name)||!deliver(&s,o->sequence_end(o->ctx,q,id,name))) return s.status;
    }
    if(s.r.at!=b.size) { malformed(&s); return s.status; }
    deliver(&s,o->finish(o->ctx,sequences));
    return s.status;
}
