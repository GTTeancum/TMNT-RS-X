#include "stock_animator_clock.h"
#include <limits.h>
#include <math.h>

static bool frame_at(MarvelStockAnimator *s,const MarvelStockAnimOps *o,MarvelStockAnimFrame *f)
{
    return o->frame&&o->frame(o->ctx,s->clip,s->frame,f)&&isfinite(f->duration)&&
           (!f->message_count||f->messages);
}

static bool mark_changed(MarvelStockAnimator *s,const MarvelStockAnimOps *o)
{
    s->just_changed=true;
    if (!o->allow_frame_messages||!o->allow_frame_messages(o->ctx)) return true;
    MarvelStockAnimFrame f={0};
    if (!frame_at(s,o,&f)) return false;
    for (size_t i=0;i<f.message_count;++i) {
        const MarvelCookedFrameMessage *m=&f.messages[i];
        if (m->only_once&&s->looped_once) continue;
        if (m->kind==MARVEL_COOKED_FRAME_CUSTOM) {
            if (o->dispatch_custom&&!o->dispatch_custom(o->ctx,m)) return false;
        } else if (m->kind==MARVEL_COOKED_FRAME_STRING) {
            if (o->dispatch_string&&!o->dispatch_string(o->ctx,m)) return false;
        } else if (m->kind==MARVEL_COOKED_FRAME_SOUND) {
            if (!o->audio_messages_enabled||!o->is_audible_on_screen||!o->is_loading) return false;
            if (!o->audio_messages_enabled(o->ctx)||!s->visible||!o->is_audible_on_screen(o->ctx)||
                o->is_loading(o->ctx))
                continue;
            uintptr_t cue;
            bool looped;
            if (!o->resolve_sound||!o->play_sound_default_slot||
                !o->resolve_sound(o->ctx,m->value,&cue,&looped))
                return false;
            if (looped) s->looping_sound=cue;
            if (!o->play_sound_default_slot(o->ctx,cue)) return false;
        } else return false;
    }
    return true;
}

static bool load_current_delay(MarvelStockAnimator *s,const MarvelStockAnimOps *o)
{
    MarvelStockAnimFrame f={0};
    if (!frame_at(s,o,&f)) return false;
    s->delay=f.duration;
    return true;
}

bool marvel_stock_animator_replay(MarvelStockAnimator *s,const MarvelStockAnimOps *o,bool reset_reverse)
{
    MarvelCookedClip a={0};
    MarvelStockAnimFrame prior={0};
    if (!s||!o||!o->clip) return false;
    if (!s->has_data) return true;
    if (!o->clip(o->ctx,s->clip,&a)||a.frame_count>(size_t)INT32_MAX) return false;
    if (s->frame<0||(size_t)s->frame>=a.frame_count) return true;
    if (!frame_at(s,o,&prior)) return false;
    if (reset_reverse) s->reverse=false;
    s->frame=s->reverse?(int32_t)a.frame_count-1:0;
    /* Replay's first-frame messages run before clock/paused/Visible reset;
     * changing CurrentAnimationID has a deliberately different order. */
    if (!mark_changed(s,o)) return false;
    s->time_to_frame=0.0f;
    s->visible=true;
    s->paused=false;
    s->finished=false;
    return load_current_delay(s,o);
}

bool marvel_stock_animator_play(MarvelStockAnimator *s,const MarvelStockAnimOps *o,
                                 int32_t id,bool keep_frame,float speed)
{
    if (!s||!o||!o->clip||!isfinite(speed)) return false;
    const int32_t previous=s->clip,old_frame=s->frame;
    const float old_delay=s->delay;
    if (id>=0&&s->has_data) {
        s->visible=true;
        s->paused=false;
        if (id!=s->clip) {
            MarvelCookedClip a={0};
            if (!o->clip(o->ctx,id,&a)||!a.frame_count||a.frame_count>(size_t)INT32_MAX)
                return false;
            s->clip=id;s->reverse=false;s->frame=0;s->looped_once=false;s->looping_sound=0;
            s->time_to_frame=0.0f;s->finished=false;
            s->cycle_last=a.cycle_last;s->freeze_allowed_only=a.freeze_allowed_only;s->loop_frame=a.loop_frame;
            if (!load_current_delay(s,o)||!mark_changed(s,o)) return false;
        }
    }
    if (keep_frame&&s->has_data) {
        MarvelCookedClip a={0};
        if (!o->clip(o->ctx,s->clip,&a)||a.frame_count>(size_t)INT32_MAX) return false;
        const int32_t last=a.frame_count?(int32_t)a.frame_count-1:0;
        s->frame=old_frame<0?0:old_frame>last?last:old_frame;
        s->time_to_frame=0.0f;
        for (int32_t i=0;i<s->frame;++i) {
            MarvelStockAnimFrame f={0};
            if (!o->frame||!o->frame(o->ctx,s->clip,i,&f)||!isfinite(f.duration)) return false;
            s->time_to_frame+=f.duration;
        }
        s->delay=old_delay;
    } else if (s->clip==previous&&!marvel_stock_animator_replay(s,o,false))
        return false;
    s->play_speed=speed;
    return true;
}

bool marvel_stock_animator_tick(MarvelStockAnimator *s,const MarvelStockAnimOps *o,float dt)
{
    if (!s||!o||!isfinite(dt)||dt<0.0f||!isfinite(s->play_speed)) return false;
    if (s->blink_type) {
        s->blink_timer+=dt;
        if (s->blink_timer>s->blink_time) {
            s->is_blinking=!s->is_blinking;
            s->blink_timer=0.0f;
            if ((s->blink_type==1u||s->blink_type==2u)&&
                (!o->apply_blink||!o->apply_blink(o->ctx,s->blink_type,s->is_blinking)))
                return false;
        }
    }
    s->just_changed=false;
    if (s->paused||!s->has_data) return true;
    const bool previously_finished=s->finished;
    s->finished=false;
    const volatile float elapsed=dt*s->play_speed;
    s->delay-=elapsed;
    if (s->looping_sound&&s->visible&&
        (!o->play_sound_default_slot||!o->play_sound_default_slot(o->ctx,s->looping_sound)))
        return false;
    if (s->delay>=0.000009999999747378752f) return true;
    s->delay=0.0f;
    MarvelCookedClip a={0};
    if (!o->clip||!o->clip(o->ctx,s->clip,&a)||a.frame_count>(size_t)INT32_MAX||
        s->frame<0||(size_t)s->frame>=a.frame_count)
        return false;
    const bool boundary=s->reverse?s->frame==0:s->frame==(int32_t)a.frame_count-1;
    if (boundary) {
        if (s->cycle_last) {
            MarvelStockAnimFrame f={0};
            if (!frame_at(s,o,&f)) return false;
            s->time_to_frame+=f.duration;
            s->paused=true;
            s->finished=true;
        } else {
            s->looped_once=true;
            if (previously_finished) {
                s->frame=s->reverse?(int32_t)a.frame_count-1:s->loop_frame;
                s->time_to_frame=0.0f;
                if (!mark_changed(s,o)) return false;
            } else s->finished=true;
        }
    } else {
        MarvelStockAnimFrame f={0};
        if (!frame_at(s,o,&f)) return false;
        s->time_to_frame+=f.duration;
        s->frame+=s->reverse?-1:1;
        if (!mark_changed(s,o)) return false;
    }
    /* The callback may have synchronously changed the current clip/frame.
     * Stock re-reads the live current frame here and discards time debt. */
    return !s->just_changed||load_current_delay(s,o);
}
