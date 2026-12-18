#include "cooked_scene_role_bind.h"

typedef struct FieldCtx { const MarvelStage01ObjectSink *sink;void *row; } FieldCtx;
static bool field(void *x,const MarvelCookedRoleField *value)
{
    FieldCtx *b=x;
    return b->sink->role_field(b->sink->world,b->row,value);
}
bool marvel_stage01_read_scene_role(void *x,size_t index,const MarvelCookedObjectPrefix *row,MarvelCookedReader *r)
{
    const MarvelStage01ObjectSink *s=x;
    if (!s||!row||!r||!s->begin||!s->role_field||!s->texture_actor||!s->finish||!s->discard)
        return false;
    const bool texture=marvel_cooked_string_equals(row->reader_name,"ParisSerializer.TextureGameObjectReadWriter");
    const MarvelCookedStageType type=marvel_cooked_stage01_role_type(row->reader_name);
    if (!texture&&type==MARVEL_COOKED_STAGE_UNSUPPORTED) return false;
    void *candidate=NULL;
    if (!s->begin(s->world,index,row,type,texture,&candidate)||!candidate) return false;
    MarvelCookedReader cursor=*r;
    bool ok;
    if (texture) {
        MarvelCookedTextureActor a={0};
        ok=marvel_cooked_texture_tail(&cursor,&a)&&cursor.at==cursor.bytes.size&&
           s->texture_actor(s->world,candidate,&a);
    } else {
        FieldCtx b={s,candidate};
        ok=marvel_cooked_stage01_role_read(&cursor,type,field,&b);
    }
    if (!ok||cursor.at!=cursor.bytes.size||!s->finish(s->world,candidate)) {
        s->discard(s->world,candidate);
        return false;
    }
    *r=cursor;
    return true;
}
