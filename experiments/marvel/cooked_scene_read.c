#include "cooked_scene_read.h"
#include <limits.h>
#include <math.h>
#include <string.h>

bool marvel_cooked_read_bytes(MarvelCookedReader *r,size_t n,MarvelCookedBytes *out)
{
    if (!r||!out||!r->bytes.data||r->at>r->bytes.size||n>r->bytes.size-r->at)
        return false;
    *out=(MarvelCookedBytes){r->bytes.data+r->at,n};
    r->at+=n;
    return true;
}
static bool byte(MarvelCookedReader *r,uint8_t *out)
{
    MarvelCookedBytes b;
    if (!out||!marvel_cooked_read_bytes(r,1,&b)) return false;
    *out=b.data[0];
    return true;
}
static bool uint(MarvelCookedReader *r,uint32_t *out)
{
    MarvelCookedBytes b;
    if (!out||!marvel_cooked_read_bytes(r,4,&b)) return false;
    *out=(uint32_t)b.data[0]|((uint32_t)b.data[1]<<8)|((uint32_t)b.data[2]<<16)|((uint32_t)b.data[3]<<24);
    return true;
}
bool marvel_cooked_i32(MarvelCookedReader *r,int32_t *out)
{
    uint32_t word;
    if (!out||!uint(r,&word)) return false;
    *out=word<=INT32_MAX?(int32_t)word:INT32_MIN+(int32_t)(word-UINT32_C(0x80000000));
    return true;
}
bool marvel_cooked_f32(MarvelCookedReader *r,float *out)
{
    uint32_t word;
    if (!out||sizeof *out!=sizeof word||!uint(r,&word)) return false;
    memcpy(out,&word,sizeof word);
    return true;
}
bool marvel_cooked_flag(MarvelCookedReader *r,bool *out)
{
    uint8_t v;
    if (!out||!byte(r,&v)) return false;
    *out=v!=0;
    return true;
}
bool marvel_cooked_string(MarvelCookedReader *r,MarvelCookedBytes *out)
{
    uint32_t length=0;
    for (unsigned i=0;i<5;++i) {
        uint8_t v;
        if (!byte(r,&v)||(i==4&&v>7u)) return false;
        length|=(uint32_t)(v&127u)<<(i*7u);
        if (!(v&128u)) return marvel_cooked_read_bytes(r,(size_t)length,out);
    }
    return false;
}
bool marvel_cooked_string_equals(MarvelCookedBytes a,const char *s)
{
    return a.data&&s&&strlen(s)==a.size&&memcmp(a.data,s,a.size)==0;
}
static bool named(MarvelCookedReader *r,const char *s)
{
    MarvelCookedBytes data;
    return marvel_cooked_string(r,&data)&&marvel_cooked_string_equals(data,s);
}
static unsigned nibble(uint8_t c)
{
    if (c>='0'&&c<='9') return c-'0';
    if (c>='a'&&c<='f') return c-'a'+10u;
    if (c>='A'&&c<='F') return c-'A'+10u;
    return 255u;
}
bool marvel_cooked_guid(MarvelCookedReader *r,MarvelCookedGuid *out)
{
    MarvelCookedBytes s;
    MarvelCookedGuid id;
    if (!out||!marvel_cooked_string(r,&s)||s.size!=36) return false;
    unsigned j=0;
    for (unsigned i=0;i<36;) {
        if (i==8||i==13||i==18||i==23) {
            if (s.data[i++]!='-') return false;
        } else {
            const unsigned hi=nibble(s.data[i]),lo=nibble(s.data[i+1]);
            if (hi>15||lo>15) return false;
            id.identity[j++]=(uint8_t)((hi<<4)|lo);
            i+=2;
        }
    }
    *out=id;
    return true;
}

static bool row(MarvelCookedReader *r,const MarvelCookedSceneOps *o,size_t index)
{
    MarvelCookedObjectPrefix a={0};
    MarvelCookedReader payload={0};
    int32_t stored_length,children;
    MarvelCookedBytes template_path;
    if (!named(r,"ParisSerializer.GameObjectDataReadWriter")||
        !marvel_cooked_string(r,&a.reader_name)||
        !marvel_cooked_i32(r,&stored_length)||stored_length<4||
        !marvel_cooked_read_bytes(r,(size_t)(stored_length-4),&payload.bytes)||
        !marvel_cooked_string(&payload,&a.instance_properties)||
        !marvel_cooked_i32(&payload,&children)||children!=0||
        !marvel_cooked_guid(&payload,&a.id)||!marvel_cooked_string(&payload,&a.name)||
        !marvel_cooked_f32(&payload,&a.x)||!marvel_cooked_f32(&payload,&a.y)||
        !marvel_cooked_f32(&payload,&a.z)||
        !named(&payload,"ParisSerializer.RenderPriorityIDReadWriter")||
        !marvel_cooked_string(&payload,&a.render_priority)||
        !marvel_cooked_flag(&payload,&a.starts_active)||
        !marvel_cooked_string(r,&template_path)||template_path.size!=0)
        return false;
    /* The serialized ParisObject data size includes its own four bytes;
     * this wraps the object only, not the trailing GameObjectData template. */
    return o->read_native_row(o->ctx,index,&a,&payload)&&payload.at==payload.bytes.size;
}

static bool rgba(MarvelCookedReader *r,uint8_t out[4])
{
    MarvelCookedBytes b;
    if (!marvel_cooked_read_bytes(r,4,&b)) return false;
    memcpy(out,b.data,4);
    return true;
}

bool marvel_cooked_texture_tail(MarvelCookedReader *r,MarvelCookedTextureActor *out)
{
    MarvelCookedTextureActor a={0};
    if (!out||!marvel_cooked_f32(r,&a.crop_x)||!marvel_cooked_f32(r,&a.crop_y)||
        !marvel_cooked_f32(r,&a.crop_w)||!marvel_cooked_f32(r,&a.crop_h)||
        !marvel_cooked_flag(r,&a.hflip)||!marvel_cooked_f32(r,&a.origin_x)||
        !marvel_cooked_f32(r,&a.origin_y)||!marvel_cooked_f32(r,&a.parallax_x)||
        !marvel_cooked_f32(r,&a.parallax_y)||!marvel_cooked_f32(r,&a.rotation)||
        !rgba(r,a.rgba)||!marvel_cooked_string(r,&a.texture_asset_path)||
        !marvel_cooked_flag(r,&a.translucent)||!rgba(r,a.triggered_rgba)||
        !marvel_cooked_flag(r,&a.vflip))
        return false;
    *out=a;
    return true;
}

bool marvel_cooked_scene_read(MarvelCookedBytes bytes,const MarvelCookedSceneOps *o,MarvelCookedSceneData *out)
{
    MarvelCookedReader r={.bytes=bytes};
    MarvelCookedSceneData s={0};
    int32_t n;
    if (!o||!out||!o->read_native_row||!o->group_member||!o->group_complete||
        !named(&r,"ParisSerializer.Scene2dReadWriter")||!rgba(&r,s.rgba)||
        !marvel_cooked_string(&r,&s.base_scene)||!marvel_cooked_i32(&r,&s.camera_type)||
        !marvel_cooked_i32(&r,&n)||n<0||(size_t)n>r.bytes.size-r.at)
        return false;
    s.row_count=(size_t)n;
    for (size_t i=0;i<s.row_count;++i)
        if (!row(&r,o,i)) return false;
    if (!marvel_cooked_i32(&r,&n)||n<0||(size_t)n>r.bytes.size-r.at) return false;
    s.group_count=(size_t)n;
    for (size_t i=0;i<s.group_count;++i) {
        int32_t difficulty,group_type,m;
        MarvelCookedBytes name;
        if (!marvel_cooked_i32(&r,&difficulty)||!marvel_cooked_i32(&r,&m)||m<0||
            (size_t)m>(r.bytes.size-r.at)/37u)
            return false;
        for (int32_t j=0;j<m;++j) {
            MarvelCookedGuid id;
            if (!marvel_cooked_guid(&r,&id)||!o->group_member(o->ctx,i,id)) return false;
        }
        if (!marvel_cooked_string(&r,&name)||!marvel_cooked_i32(&r,&group_type)||
            !o->group_complete(o->ctx,i,difficulty,name,group_type))
            return false;
    }
    if (!marvel_cooked_string(&r,&s.hud)||!marvel_cooked_string(&r,&s.music)||
        !marvel_cooked_string(&r,&s.music_intro)||!marvel_cooked_f32(&r,&s.offset_x)||
        !marvel_cooked_f32(&r,&s.offset_y)||!marvel_cooked_string(&r,&s.playfield)||
        !marvel_cooked_flag(&r,&s.spawner_requested_enabled)||r.at!=bytes.size)
        return false;
    *out=s;
    return true;
}
