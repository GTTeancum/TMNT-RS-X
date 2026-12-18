#include "cooked_animation_read.h"

static bool count_32(MarvelCookedReader *r,size_t *out)
{
    int32_t v;
    if (!marvel_cooked_i32(r,&v)||v<0||(size_t)v>r->bytes.size-r->at) return false;
    *out=(size_t)v;
    return true;
}
static bool rect(MarvelCookedReader *r,MarvelCookedRect *o)
{
    return marvel_cooked_i32(r,&o->x)&&marvel_cooked_i32(r,&o->y)&&
           marvel_cooked_i32(r,&o->w)&&marvel_cooked_i32(r,&o->h);
}
static bool boxes(MarvelCookedReader *r,const MarvelCookedAnimatorOps *o,size_t c,size_t f,bool attack)
{
    size_t n;
    if (!count_32(r,&n)) return false;
    for (size_t i=0;i<n;++i) {
        MarvelCookedBytes name;
        MarvelCookedRect b;
        if (!rect(r,&b)||!marvel_cooked_string(r,&name)||!o->hitbox(o->ctx,c,f,i,attack,b,name))
            return false;
    }
    return true;
}

static bool message(MarvelCookedReader *r,const MarvelCookedAnimatorOps *o,size_t c,size_t f,size_t i)
{
    MarvelCookedBytes type;
    MarvelCookedFrameMessage m={0};
    if (!marvel_cooked_string(r,&type)) return false;
    if (marvel_cooked_string_equals(type,"ParisSerializer.AnimationCustomMessageReadWriter")) {
        m.kind=MARVEL_COOKED_FRAME_CUSTOM;
        if (!marvel_cooked_flag(r,&m.only_once)||!marvel_cooked_i32(r,&m.custom_type)) return false;
    } else if (marvel_cooked_string_equals(type,"ParisSerializer.AnimationAudioMessageReadWriter")) {
        m.kind=MARVEL_COOKED_FRAME_SOUND;
        if (!marvel_cooked_flag(r,&m.only_once)) return false;
    } else if (marvel_cooked_string_equals(type,"ParisSerializer.AnimationStringMessageReadWriter")) {
        m.kind=MARVEL_COOKED_FRAME_STRING;
        if (!marvel_cooked_flag(r,&m.only_once)) return false;
    } else {
        return o->read_other_typed_message&&o->read_other_typed_message(o->ctx,c,f,i,type,r);
    }
    return marvel_cooked_string(r,&m.value)&&o->message(o->ctx,c,f,i,&m);
}

static bool frame(MarvelCookedReader *r,const MarvelCookedAnimatorOps *o,size_t c,size_t f)
{
    MarvelCookedFrame a={0};
    MarvelCookedBytes name,id;
    size_t n;
    if (!count_32(r,&n)) return false;
    for (size_t i=0;i<n;++i) {
        float x,y;
        if (!marvel_cooked_string(r,&name)||!marvel_cooked_f32(r,&x)||!marvel_cooked_f32(r,&y)||
            !o->anchor(o->ctx,c,f,i,name,x,y))
            return false;
    }
    if (!boxes(r,o,c,f,true)||!marvel_cooked_f32(r,&a.duration)||
        !marvel_cooked_flag(r,&a.freezable)||!count_32(r,&n))
        return false;
    for (size_t i=0;i<n;++i)
        if (!message(r,o,c,f,i)) return false;
    if (!marvel_cooked_f32(r,&a.x)||!marvel_cooked_f32(r,&a.y)||
        !rect(r,&a.atlas_rect)||!marvel_cooked_read_bytes(r,1,&id)||
        !boxes(r,o,c,f,false))
        return false;
    a.texture_id=id.data[0];
    return o->frame(o->ctx,c,f,&a);
}

bool marvel_cooked_animator(MarvelCookedBytes bytes,const MarvelCookedAnimatorOps *o,MarvelCookedAnimatorMeta *out)
{
    MarvelCookedReader r={.bytes=bytes};
    MarvelCookedAnimatorMeta a={0};
    MarvelCookedBytes name;
    if (!o||!out||!o->anchor||!o->hitbox||!o->message||!o->frame||!o->clip||
        !o->palette||!o->texture||!marvel_cooked_string(&r,&name)||
        !marvel_cooked_string_equals(name,"ParisSerializer.Animator2dDataReadWriter")||
        !count_32(&r,&a.clips))
        return false;
    for (size_t c=0;c<a.clips;++c) {
        MarvelCookedClip q={0};
        if (!marvel_cooked_flag(&r,&q.cycle_last)||!count_32(&r,&q.frame_count))
            return false;
        for (size_t f=0;f<q.frame_count;++f)
            if (!frame(&r,o,c,f)) return false;
        if (!marvel_cooked_flag(&r,&q.freeze_allowed_only)||!marvel_cooked_i32(&r,&q.loop_frame)||
            !marvel_cooked_string(&r,&q.name)||!o->clip(o->ctx,c,&q))
            return false;
    }
    if (!marvel_cooked_i32(&r,&a.base_texture_count)||!count_32(&r,&a.palette_count)) return false;
    for (size_t i=0;i<a.palette_count;++i)
        if (!marvel_cooked_string(&r,&name)||!o->palette(o->ctx,i,name)) return false;
    if (!marvel_cooked_string(&r,&a.shader_palette)||!count_32(&r,&a.texture_count)) return false;
    for (size_t i=0;i<a.texture_count;++i)
        if (!marvel_cooked_string(&r,&name)||!o->texture(o->ctx,i,name)) return false;
    if (r.at!=bytes.size) return false;
    *out=a;
    return true;
}
