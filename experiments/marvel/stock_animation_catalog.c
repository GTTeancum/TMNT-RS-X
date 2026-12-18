#include "stock_animation_catalog.h"
#include <limits.h>
#include <stdlib.h>

typedef struct Builder {
    MarvelStockAnimCatalog a;
    size_t first_frame,anchor_start,attack_start,defender_start,message_start;
} Builder;

static void *grow(void *p,size_t used,size_t *capacity,size_t width)
{
    if (used<*capacity) return p;
    if (*capacity>SIZE_MAX/2) return NULL;
    const size_t n=*capacity?2u * (*capacity):8u;
    if (n>SIZE_MAX/width) return NULL;
    void *out=realloc(p,n*width);
    if (out) *capacity=n;
    return out;
}
#define RESERVE(list,count,cap) do { \
    void *p=grow(b->a.list,b->a.count,&b->a.cap,sizeof *b->a.list); \
    if (!p) return false; b->a.list=p; \
} while (0)

static bool frame_id(const Builder *b,size_t clip,size_t frame)
{
    return clip==b->a.nclips&&frame==b->a.nframes-b->first_frame;
}

static bool anchor(void *ctx,size_t clip,size_t frame,size_t index,MarvelCookedBytes name,float x,float y)
{
    Builder *b=ctx;
    if (!frame_id(b,clip,frame)||index!=b->a.nanchors-b->anchor_start) return false;
    RESERVE(anchors,nanchors,anchor_capacity);
    b->a.anchors[b->a.nanchors++]=(MarvelStockAnimAnchor){name,x,y};
    return true;
}
static bool box(void *ctx,size_t clip,size_t frame,size_t index,bool attack,MarvelCookedRect r,MarvelCookedBytes name)
{
    Builder *b=ctx;
    if (!frame_id(b,clip,frame)) return false;
    const MarvelStockAnimBox v={r,name};
    if (attack) {
        if (index!=b->a.nattack-b->attack_start) return false;
        RESERVE(attack,nattack,attack_capacity);
        b->a.attack[b->a.nattack++]=v;
    } else {
        if (index!=b->a.ndefender-b->defender_start) return false;
        RESERVE(defender,ndefender,defender_capacity);
        b->a.defender[b->a.ndefender++]=v;
    }
    return true;
}
static bool message(void *ctx,size_t clip,size_t frame,size_t index,const MarvelCookedFrameMessage *m)
{
    Builder *b=ctx;
    if (!frame_id(b,clip,frame)||index!=b->a.nmessages-b->message_start) return false;
    RESERVE(messages,nmessages,message_capacity);
    b->a.messages[b->a.nmessages++]=*m;
    return true;
}
static bool add_frame(void *ctx,size_t clip,size_t frame,const MarvelCookedFrame *u)
{
    Builder *b=ctx;
    if (!frame_id(b,clip,frame)) return false;
    RESERVE(frames,nframes,frame_capacity);
    b->a.frames[b->a.nframes++]=(MarvelStockAnimFrameRecord){
        .value=*u,.anchors={b->anchor_start,b->a.nanchors-b->anchor_start},
        .attack={b->attack_start,b->a.nattack-b->attack_start},
        .defender={b->defender_start,b->a.ndefender-b->defender_start},
        .messages={b->message_start,b->a.nmessages-b->message_start}
    };
    b->anchor_start=b->a.nanchors;
    b->attack_start=b->a.nattack;
    b->defender_start=b->a.ndefender;
    b->message_start=b->a.nmessages;
    return true;
}
static bool add_clip(void *ctx,size_t index,const MarvelCookedClip *q)
{
    Builder *b=ctx;
    if (index!=b->a.nclips||q->frame_count!=b->a.nframes-b->first_frame||
        q->frame_count>(size_t)INT32_MAX)
        return false;
    RESERVE(clips,nclips,clip_capacity);
    b->a.clips[b->a.nclips++]=(MarvelStockAnimClipRecord){*q,b->first_frame};
    b->first_frame=b->a.nframes;
    return true;
}
static bool palette(void *ctx,size_t index,MarvelCookedBytes name)
{
    Builder *b=ctx;
    if (index!=b->a.npalettes) return false;
    RESERVE(palettes,npalettes,palette_capacity);
    b->a.palettes[b->a.npalettes++]=name;
    return true;
}
static bool texture(void *ctx,size_t index,MarvelCookedBytes name)
{
    Builder *b=ctx;
    if (index!=b->a.ntextures) return false;
    RESERVE(textures,ntextures,texture_capacity);
    b->a.textures[b->a.ntextures++]=name;
    return true;
}
#undef RESERVE

void marvel_stock_animation_discard(MarvelStockAnimCatalog *a)
{
    if (!a) return;
    free(a->clips);free(a->frames);free(a->anchors);free(a->attack);
    free(a->defender);free(a->messages);free(a->palettes);free(a->textures);
    *a=(MarvelStockAnimCatalog){0};
}
bool marvel_stock_animation_load(MarvelStockAnimCatalog *out,MarvelCookedBytes bytes)
{
    if (!out) return false;
    Builder b={0};
    b.a.backing=bytes;
    const MarvelCookedAnimatorOps o={
        .ctx=&b,.anchor=anchor,.hitbox=box,.message=message,
        .frame=add_frame,.clip=add_clip,.palette=palette,.texture=texture
    };
    if (!marvel_cooked_animator(bytes,&o,&b.a.meta)||b.a.nclips>(size_t)INT32_MAX) {
        marvel_stock_animation_discard(&b.a);
        return false;
    }
    marvel_stock_animation_discard(out);
    *out=b.a;
    return true;
}
bool marvel_stock_animation_clip(const MarvelStockAnimCatalog *a,int32_t index,MarvelCookedClip *out)
{
    if (!a||!out||index<0||(size_t)index>=a->nclips) return false;
    *out=a->clips[index].value;
    return true;
}
const MarvelStockAnimFrameRecord *marvel_stock_animation_frame(const MarvelStockAnimCatalog *a,int32_t c,int32_t f)
{
    if (!a||c<0||f<0||(size_t)c>=a->nclips||(size_t)f>=a->clips[c].value.frame_count) return NULL;
    return a->frames+a->clips[c].first_frame+(size_t)f;
}
bool marvel_stock_animation_clock_frame(const MarvelStockAnimCatalog *a,int32_t c,int32_t f,
                                        MarvelStockAnimFrame *out)
{
    const MarvelStockAnimFrameRecord *r=marvel_stock_animation_frame(a,c,f);
    if (!out||!r) return false;
    *out=(MarvelStockAnimFrame){.duration=r->value.duration,.message_count=r->messages.count,
        .messages=r->messages.count?a->messages+r->messages.offset:NULL};
    return true;
}

static unsigned fold_ascii(unsigned c)
{
    return c>='A'&&c<='Z'?c+('a'-'A'):c;
}
static bool ascii(MarvelCookedBytes s)
{
    if (!s.data) return false;
    for (size_t i=0;i<s.size;++i)
        if (s.data[i]>127u) return false;
    return true;
}
static bool equal_name(MarvelCookedBytes a,MarvelCookedBytes b)
{
    if (a.size!=b.size) return false;
    for (size_t i=0;i<a.size;++i)
        if (fold_ascii(a.data[i])!=fold_ascii(b.data[i])) return false;
    return true;
}
bool marvel_stock_animation_lookup(const MarvelStockAnimCatalog *a,MarvelCookedBytes name,int32_t *out)
{
    if (!a||!out||!ascii(name)) return false;
    for (size_t i=a->nclips;i>0;--i) {
        const MarvelCookedBytes candidate=a->clips[i-1].value.name;
        if (!ascii(candidate)) return false;
        if (!equal_name(candidate,name)) continue;
        *out=(int32_t)(i-1);
        return true;
    }
    *out=-1;
    return true;
}
