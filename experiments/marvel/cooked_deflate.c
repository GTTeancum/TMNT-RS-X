#include "cooked_deflate.h"
#include <limits.h>
#include <zlib.h>

MarvelCookedInflateStatus marvel_cooked_inflate(MarvelCookedPull pull,void *src,
                                                uint8_t *out,size_t capacity,
                                                uint8_t *staging,size_t staging_bytes,
                                                MarvelCookedBytes *decoded)
{
    if (!decoded) return MARVEL_COOKED_INFLATE_INPUT;
    *decoded=(MarvelCookedBytes){0};
    if (!pull||!out||!capacity||!staging||!staging_bytes||staging_bytes>UINT_MAX)
        return MARVEL_COOKED_INFLATE_INPUT;
    z_stream z={0};
    if (inflateInit2(&z,-MAX_WBITS)!=Z_OK) return MARVEL_COOKED_INFLATE_BACKEND;

    MarvelCookedInflateStatus status=MARVEL_COOKED_INFLATE_INVALID;
    size_t written=0;
    bool eof=false;
    uint8_t extra;
    for (;;) {
        if (!z.avail_in&&!eof) {
            size_t got=0;
            if (!pull(src,staging,staging_bytes,&got)||got>staging_bytes) {
                status=MARVEL_COOKED_INFLATE_INPUT;
                break;
            }
            eof=got==0;
            z.next_in=staging;
            z.avail_in=(uInt)got;
        }
        /* If exactly full, permit a status-only finalization, but forbid
         * even one more decoded byte. no unchecked allocations. */
        const bool full=written==capacity;
        const size_t remain=capacity-written;
        const uInt room=full?1u:remain>UINT_MAX?UINT_MAX:(uInt)remain;
        z.next_out=full?&extra:out+written;
        z.avail_out=room;
        const uInt before=z.avail_in;
        const int r=inflate(&z,Z_NO_FLUSH);
        const size_t produced=room-z.avail_out;
        if (full&&produced) {status=MARVEL_COOKED_INFLATE_LIMIT;break;}
        written+=produced;
        if (r==Z_STREAM_END) {
            if (z.avail_in) break;
            size_t got=0;
            if (!eof&&(!pull(src,staging,staging_bytes,&got)||got>staging_bytes)) {
                status=MARVEL_COOKED_INFLATE_INPUT;
                break;
            }
            if (got||!written) break;
            status=MARVEL_COOKED_INFLATE_OK; break;
        }
        if (r!=Z_OK&&r!=Z_BUF_ERROR) break;
        if (!produced&&before==z.avail_in&&(eof||z.avail_in)) break;
    }
    inflateEnd(&z);
    if (status==MARVEL_COOKED_INFLATE_OK) *decoded=(MarvelCookedBytes){out,written};
    return status;
}
