#ifndef OPENING_TEXTURE_XNB_META_H
#define OPENING_TEXTURE_XNB_META_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { MXT_XNB_MAX_AXIS=4096,MXT_XNB_MAX_MIPS=13,MXT_XNB_MAX_DECODED=96*1048576 };
typedef enum { MXT_OK=0,MXT_BAD,MXT_TRUNCATED,MXT_UNSUPPORTED,MXT_LIMIT } MxtStatus;
typedef enum { MXT_COLOR_RGBA8=0,MXT_DXT1=4,MXT_DXT3=5,MXT_DXT5=6 } MxtFormat;
typedef struct { uint32_t width,height,block_bytes,offset; } MxtMip;
typedef struct {
    MxtFormat format; uint32_t width,height,mip_count,xnb_bytes;
    unsigned observed_mip_records;
    bool complete_stream_verified; /* false for prefix-only intake */
    MxtMip mip[MXT_XNB_MAX_MIPS];
} MxtMeta;
typedef struct {
    void *ctx;
    /* Decompressed XNB cursor created at offset zero. read_exact accepts
     * small metadata buffers only; never points at owned texel storage. */
    bool (*read_exact)(void *,uint8_t *,unsigned);
    /* Optional no-exposure consumption for later full layout-only walk,
     * after approval. May internally inflate/remove encoded block bytes. */
    bool (*skip_exact)(void *,uint32_t);
    /* Confirm exact decoded EOF and exact compressed item terminator/no
     * trailing input. Do not use package entry length alone as this witness. */
    bool (*finish_exact)(void *,uint32_t);
} MxtSource;
typedef struct {
    const MxtSource *s;
    uint32_t at,limit;
    MxtStatus status;
} MxtCursor;
static inline bool mxt_read(MxtCursor *c,uint8_t *out,unsigned n)
{
    if (c->at>c->limit||n>c->limit-c->at) { c->status=MXT_BAD;return false; }
    if (!c->s->read_exact(c->s->ctx,out,n)) { c->status=MXT_TRUNCATED; return false; }
    c->at+=n;return true;
}
static inline bool mxt_u32(MxtCursor *c,uint32_t *value)
{
    uint8_t b[4];
    if (!mxt_read(c,b,4)) return false;
    *value=(uint32_t)b[0]|((uint32_t)b[1]<<8)|((uint32_t)b[2]<<16)|((uint32_t)b[3]<<24);
    return true;
}
static inline bool mxt_7bit(MxtCursor *c,uint32_t *value)
{
    uint32_t v=0;
    for (unsigned i=0;i<5;++i) {
        uint8_t b;
        if (!mxt_read(c,&b,1)) return false;
        if (i==4&&b>7) { c->status=MXT_BAD;return false; }
        v|=(uint32_t)(b&127u)<<(7u*i);
        if (!(b&128u)) {
            if (i>0&&!b) { c->status=MXT_BAD;return false; } /* canonical owned form */
            *value=v; return true;
        }
    }
    c->status=MXT_BAD;return false;
}
static inline unsigned mxt_mip_limit(uint32_t w,uint32_t h)
{
    uint32_t n=w>h?w:h; unsigned count=1;
    while (n>1) { n>>=1; ++count; }
    return count;
}
static inline bool mxt_level(MxtFormat fmt,uint32_t w,uint32_t h,uint32_t *bytes)
{
    uint64_t size;
    if (!bytes||!w||!h||w>MXT_XNB_MAX_AXIS||h>MXT_XNB_MAX_AXIS) return false;
    switch (fmt) {
    case MXT_COLOR_RGBA8: size=4ull*w*h; break;
    case MXT_DXT1: size=8ull*((w+3u)/4u)*((h+3u)/4u);break;
    case MXT_DXT3:
    case MXT_DXT5: size=16ull*((w+3u)/4u)*((h+3u)/4u);break;
    default: return false;
    }
    if (size>UINT32_MAX) return false;
    *bytes=(uint32_t)size;return true;
}
/* prefix mode reads only through mip0 length (85 B for owned headers), not
 * a single sample byte. Computes exact expected totals from typed metadata;
 * reports only actual observed mip index(es), no successful outer EOF claim.
 * full mode uses explicit skip and EOF callbacks; performs no texture decode,
 * upload, GPU sampling assertion or resident allocation. */
static inline MxtStatus mxt_texture_meta(const MxtSource *s,bool full,MxtMeta *out)
{
    static const char reader_name[]="Microsoft.Xna.Framework.Content.Texture2DReader";
    if (!s||!s->read_exact||!out||(full&&(!s->skip_exact||!s->finish_exact))) return MXT_BAD;
    MxtCursor c={s,0,MXT_XNB_MAX_DECODED,MXT_OK};
    MxtMeta t={0};
    uint8_t signature[6],name[sizeof reader_name-1];
    uint32_t readers,n,ver,shared,root,fmt,w,h,mips;
    if (!mxt_read(&c,signature,sizeof signature)) return c.status;
    if (memcmp(signature,"XNB",3)) return MXT_BAD;
    if (signature[3]!='w'||signature[4]!=5||signature[5]!=1) return MXT_UNSUPPORTED;
    if (!mxt_u32(&c,&t.xnb_bytes)) return c.status;
    if (t.xnb_bytes<10) return MXT_BAD;
    if (t.xnb_bytes>MXT_XNB_MAX_DECODED) return MXT_LIMIT;
    c.limit=t.xnb_bytes;
    if (!mxt_7bit(&c,&readers)||!mxt_7bit(&c,&n)) return c.status;
    if (readers!=1||n!=sizeof name) return MXT_UNSUPPORTED;
    if (!mxt_read(&c,name,sizeof name)) return c.status;
    if (memcmp(name,reader_name,sizeof name)) return MXT_UNSUPPORTED;
    if (!mxt_u32(&c,&ver)||!mxt_7bit(&c,&shared)||!mxt_7bit(&c,&root)) return c.status;
    if (ver||shared||root!=1) return MXT_UNSUPPORTED;
    if (!mxt_u32(&c,&fmt)||!mxt_u32(&c,&w)||!mxt_u32(&c,&h)||!mxt_u32(&c,&mips))
        return c.status;
    if (!w||!h||!mips||w>INT32_MAX||h>INT32_MAX||mips>INT32_MAX) return MXT_BAD;
    if (w>MXT_XNB_MAX_AXIS||h>MXT_XNB_MAX_AXIS) return MXT_LIMIT;
    if (mips>mxt_mip_limit(w,h)||mips>MXT_XNB_MAX_MIPS) return MXT_BAD;
    if (fmt!=MXT_COLOR_RGBA8&&fmt!=MXT_DXT1&&fmt!=MXT_DXT3&&fmt!=MXT_DXT5)
        return MXT_UNSUPPORTED;
    t.format=(MxtFormat)fmt;t.width=w;t.height=h;t.mip_count=mips;
    uint64_t cursor=c.at;
    for (unsigned i=0;i<mips;++i) {
        uint32_t bytes;
        if (!mxt_level(t.format,w,h,&bytes)||cursor+4u+bytes>c.limit) return MXT_BAD;
        t.mip[i]=(MxtMip){w,h,bytes,(uint32_t)cursor+4u};
        cursor+=4u+bytes;
        w=w>1?w/2u:1u; h=h>1?h/2u:1u;
    }
    if (cursor!=c.limit) return MXT_BAD;
    for (unsigned i=0;i<(full?mips:1u);++i) {
        uint32_t got;
        if (!mxt_u32(&c,&got)) return c.status;
        if (c.at!=t.mip[i].offset||got!=t.mip[i].block_bytes) return MXT_BAD;
        t.observed_mip_records++;
        if (full) {
            if (!s->skip_exact(s->ctx,got)) return MXT_TRUNCATED;
            c.at+=got; /* bounded by computed cursor and matching length */
        }
    }
    if (full) {
        if (c.at!=c.limit||!s->finish_exact(s->ctx,c.limit)) return MXT_BAD;
        t.complete_stream_verified=true;
    }
    *out=t;return MXT_OK;
}
/* Optional residency estimate for one actual linear R8G8B8A8 mip. Does not
 * authorize materializing the pixel data, pitch/offset registration or use
 * of a resource as compressed/indexed. Use actual larger registered size
 * if native alignment/hardware padding consumes more. */
static inline bool mxt_linear_color_budget(const MxtMeta *m,unsigned byte_align,
    uint32_t *pitch,uint64_t *bytes)
{
    if (!m||!pitch||!bytes||!m->width||!m->height||!byte_align||
        (byte_align&(byte_align-1u))||m->format!=MXT_COLOR_RGBA8||m->mip_count!=1||
        !m->observed_mip_records||m->width>MXT_XNB_MAX_AXIS||m->height>MXT_XNB_MAX_AXIS||
        m->mip[0].block_bytes!=4u*m->width*m->height) return false;
    const uint64_t p=(4ull*m->width+byte_align-1u)&~((uint64_t)byte_align-1u);
    if (p>UINT32_MAX) return false;
    *pitch=(uint32_t)p;*bytes=p*m->height;return true;
}
#endif
