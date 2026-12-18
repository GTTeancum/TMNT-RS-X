#include "cooked_content_source.h"
#include <string.h>

static bool sep(uint8_t a)
{
    return a=='/'||a=='\\';
}

static bool safe_path(MarvelCookedBytes name,char *path,size_t room)
{
    if (!path||!name.data||!name.size||room==0) return false;
    size_t n=0,start=0;
    if (sep(name.data[0])||sep(name.data[name.size-1])) return false;
    for (size_t i=0;i<name.size;++i) {
        const uint8_t a=name.data[i];
        if (a<32u||a>=127u||a==':'||a=='*'||a=='?'||a=='"'||a=='<'||a=='>'||a=='|')
            return false;
        if (sep(a)) {
            const size_t count=i-start;
            if (!count||(count==1&&name.data[start]=='.')||
                (count==2&&name.data[start]=='.'&&name.data[start+1]=='.'))
                return false;
            start=i+1;
        }
        if (n>=room-1) return false;
        path[n++]=sep(a)?'/':(char)a;
    }
    const size_t tail=name.size-start;
    if (tail==1&&name.data[start]=='.') return false;
    if (tail==2&&name.data[start]=='.'&&name.data[start+1]=='.') return false;
    bool explicit_extension=false;
    for (size_t i=start;i<n;++i)
        if (path[i]=='.') explicit_extension=true;
    if (explicit_extension) {
        if (tail<=5||memcmp(path+n-5,".zpbn",5)!=0) return false;
        path[n]=0;
        return true;
    }
    static const char suffix[]=".zpbn";
    if (room-n<sizeof suffix) return false;
    memcpy(path+n,suffix,sizeof suffix);
    return true;
}

typedef struct PullState { const MarvelCookedFileOps *ops;void *handle; } PullState;
static bool stream(void *x,void *out,size_t capacity,size_t *count)
{
    PullState *s=x;
    return s->ops->pull(s->ops->ctx,s->handle,out,capacity,count);
}

MarvelCookedContentStatus marvel_cooked_open_typed(MarvelCookedBytes name,
                                                   const MarvelCookedFileOps *o,
                                                   char *path,size_t path_room,
                                                   uint8_t *bytes,size_t capacity,
                                                   uint8_t *staging,size_t staging_room,
                                                   MarvelCookedBytes *decoded)
{
    if (!decoded) return MARVEL_COOKED_CONTENT_STREAM;
    *decoded=(MarvelCookedBytes){0};
    if (!o||!o->open_relative||!o->pull||!o->close) return MARVEL_COOKED_CONTENT_STREAM;
    if (!safe_path(name,path,path_room)) return MARVEL_COOKED_CONTENT_BAD_PATH;
    PullState s={.ops=o};
    if (!o->open_relative(o->ctx,path,&s.handle)) return MARVEL_COOKED_CONTENT_MISSING;
    const MarvelCookedInflateStatus z=marvel_cooked_inflate(stream,&s,bytes,capacity,staging,staging_room,decoded);
    o->close(o->ctx,s.handle);
    if (z==MARVEL_COOKED_INFLATE_OK) return MARVEL_COOKED_CONTENT_OK;
    if (z==MARVEL_COOKED_INFLATE_LIMIT) return MARVEL_COOKED_CONTENT_LIMIT;
    if (z==MARVEL_COOKED_INFLATE_BACKEND) return MARVEL_COOKED_CONTENT_BACKEND;
    if (z==MARVEL_COOKED_INFLATE_INVALID) return MARVEL_COOKED_CONTENT_CORRUPT;
    return MARVEL_COOKED_CONTENT_STREAM;
}
