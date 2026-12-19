/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Xbox reader for the recovered Python installer's streaming ZIP_STORED
 * profile. Do not turn this into a generic ZIP extractor or a write path. */
#include "tmnx_assets.h"
#include <errno.h>
#include <stdio.h>                  /* SEEK_* and EOF, not native FILE views. */
#include <stdlib.h>
#include <string.h>
#include <windows.h>

enum {
    ZIP_END = 22, ZIP_CENTRAL = 46, ZIP_LOCAL = 30,
    ZIP_MAX_ENTRIES = 16384, ZIP_MAX_CENTRAL = 4 * 1024 * 1024,
    ZIP_NAME_CACHE = 256 * 1024, ZIP_MAX_NAME = TMNX_ASSET_NAME_MAX,
    ZIP_META_BUFFER = 4096, TEXT_BUFFER = 1024,
    ZIP_UTF8 = 0x0800
};
#define ZIP_MAX_SIZE UINT32_C(0x7fffffff)
#define UNKNOWN_POS UINT32_MAX

typedef struct {
    HANDLE handle;
    uint32_t at;                   /* UNKNOWN_POS after a native error. */
} NativeFile;

typedef struct {
    uint32_t localAt, bytes, nameAt, crc;
    uint16_t nameLen, profile;      /* Needed version in low 8 bits + UTF-8 flag. */
} ZipEntry;

_Static_assert(sizeof(ZipEntry) == 20, "stock Xbox ZIP index memory budget");

typedef struct {
    NativeFile guard;               /* Read-sharing only; pins published archive. */
    ZipEntry *entries;
    unsigned char *names;           /* Optional packed cache; immutable. */
    uint32_t count;
} ZipIndex;
static ZipIndex zip;

struct TmnxAssetFile {
    NativeFile native;
    uint32_t dataAt, bytes, pos;
    uint32_t textAt, textLen;
    bool error;
    unsigned char text[TEXT_BUFFER];
};

struct TmnxAssetDir {
    NativeFile native;              /* Open only for the disk-backed name index. */
    uint32_t next, end;
    unsigned prefixLen;
};

static uint32_t minU32(uint32_t a, uint32_t b) { return a < b ? a : b; }
static bool fits(uint32_t at, uint32_t n, uint32_t end)
{
    return at <= end && n <= end - at;
}
static uint16_t le16(const unsigned char *p)
{
    return (uint16_t)((uint16_t)p[0] | (uint16_t)p[1] << 8);
}
static uint32_t le32(const unsigned char *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static unsigned char fold(unsigned char c)
{
    return c >= 'A' && c <= 'Z' ? (unsigned char)(c + ('a' - 'A')) : c;
}
static bool sep(unsigned char c) { return c == '/' || c == '\\'; }

static bool nativeOpen(NativeFile *f)
{
    f->at = UNKNOWN_POS;
    f->handle = CreateFileA(TMNX_ASSET_ZIP, GENERIC_READ, FILE_SHARE_READ,
                            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    return f->handle != INVALID_HANDLE_VALUE;
}

static int nativeClose(NativeFile *f)
{
    if (f->handle == INVALID_HANDLE_VALUE)
        return 0;
    int ok = CloseHandle(f->handle);
    f->handle = INVALID_HANDLE_VALUE;
    f->at = UNKNOWN_POS;
    return ok ? 0 : -1;
}

/* Cached DOS I/O, not FILE_FLAG_NO_BUFFERING: ZIP payloads can start at
 * unaligned offsets. Sequential payload reads use only ReadFile; the physical
 * cursor belongs to this handle, not the guard, another member or a worker. */
static bool nativeRead(NativeFile *f, uint32_t at, void *dst, uint32_t size,
                       uint32_t *done)
{
    *done = 0;
    if (!fits(at, size, ZIP_MAX_SIZE) || f->handle == INVALID_HANDLE_VALUE)
        return false;
    if (!size)
        return true;
    if (f->at != at) {
        if (SetFilePointer(f->handle, (LONG)at, NULL, FILE_BEGIN) != (DWORD)at) {
            f->at = UNKNOWN_POS;
            return false;
        }
        f->at = at;
    }
    while (*done < size) {
        DWORD got = 0;
        uint32_t want = size - *done;
        if (!ReadFile(f->handle, (unsigned char *)dst + *done, (DWORD)want, &got, NULL) ||
            !got || got > want) {
            f->at = UNKNOWN_POS;
            return false;
        }
        *done += (uint32_t)got;
        f->at += (uint32_t)got;
    }
    return true;
}
static bool nativeExact(NativeFile *f, uint32_t at, void *dst, uint32_t size)
{
    uint32_t done;
    return nativeRead(f, at, dst, size, &done);
}

static int compareName(const unsigned char *a, unsigned na,
                       const unsigned char *b, unsigned nb)
{
    unsigned common = na < nb ? na : nb;
    for (unsigned i = 0; i < common; ++i) {
        unsigned x = fold(a[i]), y = fold(b[i]);
        if (x != y)
            return x < y ? -1 : 1;
    }
    return (na > nb) - (na < nb);
}

/* The Win/Tk writer emits plain ASCII relative paths, slash delimiters, no
 * alternate names or empty, dot/dot-dot, trailing-dot/space components. */
static bool nameValid(const unsigned char *s, unsigned n)
{
    if (!n || n > ZIP_MAX_NAME)
        return false;
    unsigned start = 0;
    for (unsigned i = 0; i <= n; ++i) {
        unsigned char c = i < n ? s[i] : '/';
        if (c == '/') {
            if (i == start || s[i - 1] == '.' || s[i - 1] == ' ')
                return false;
            start = i + 1;
        } else if (c < ' ' || c > '~' || c == '<' || c == '>' || c == ':' ||
                   c == '"' || c == '\\' || c == '|' || c == '?' || c == '*') {
            return false;
        }
    }
    return true;
}

static const char *assetTail(const char *path)
{
    static const unsigned char root[] = TMNX_ASSET_ROOT;
    if (!path)
        return NULL;
    for (unsigned i = 0; i < sizeof(root) - 1; ++i) {
        unsigned char c = (unsigned char)path[i];
        if ((sep(c) ? '/' : fold(c)) != (sep(root[i]) ? '/' : fold(root[i])))
            return NULL;
    }
    const char *tail = path + sizeof(root) - 1;
    return !*tail ? tail : sep((unsigned char)*tail) ? tail + 1 : NULL;
}

bool tmnxAssetsOwnsPath(const char *path) { return assetTail(path) != NULL; }

static bool pathKey(const char *path, bool directoryOK, unsigned char *key,
                    unsigned *length)
{
    const char *tail = assetTail(path);
    if (!tail)
        return false;
    unsigned n = 0;
    while (*tail) {
        unsigned char c = (unsigned char)*tail++;
        if (n == ZIP_MAX_NAME) {
            /* An optional delimiter is not part of the 255-byte member name. */
            if (directoryOK && n && key[n - 1] != '/' && sep(c) && !*tail)
                break;
            return false;
        }
        key[n++] = sep(c) ? '/' : c;
    }
    if (directoryOK && n && key[n - 1] == '/') {
        if (n == 1)                 /* Extra slash after the root delimiter. */
            return false;
        --n;
    }
    if ((!n && !directoryOK) || (n && !nameValid(key, n)))
        return false;
    *length = n;
    return true;
}

typedef struct {
    NativeFile *file;
    uint32_t pos, end, head, fill;
    unsigned char bytes[ZIP_META_BUFFER];
} CentralReader;

/* Sequential and bounded; never scan or allocate the archive's payloads. */
static bool centralRead(CentralReader *r, void *out, uint32_t bytes)
{
    unsigned char *dst = out;
    if (!fits(r->pos, bytes, r->end))
        return false;
    while (bytes) {
        if (r->head == r->fill) {
            r->head = 0;
            r->fill = minU32(r->end - r->pos, sizeof(r->bytes));
            if (!r->fill || !nativeExact(r->file, r->pos, r->bytes, r->fill))
                return false;
        }
        uint32_t take = minU32(bytes, r->fill - r->head);
        memcpy(dst, r->bytes + r->head, take);
        r->head += take;
        r->pos += take;
        dst += take;
        bytes -= take;
    }
    return true;
}

static void discard(ZipIndex *p)
{
    nativeClose(&p->guard);
    free(p->entries);
    free(p->names);
    memset(p, 0, sizeof(*p));
    p->guard.handle = INVALID_HANDLE_VALUE;
}

void tmnxAssetsDiscardFailedPreflight(void)
{
    if (zip.entries)
        discard(&zip);
}

TmnxAssetsMountResult tmnxAssetsMount(void)
{
    if (zip.entries)
        return TMNX_ASSETS_OK;
    ZipIndex tmp = {.guard = {.handle = INVALID_HANDLE_VALUE}};
    if (!nativeOpen(&tmp.guard))
        return TMNX_ASSETS_UNREADABLE;

    unsigned char end[ZIP_END];
    TmnxAssetsMountResult result = TMNX_ASSETS_UNREADABLE;
    DWORD size = SetFilePointer(tmp.guard.handle, 0, NULL, FILE_END);
    if (size == (DWORD)UNKNOWN_POS)
        goto failed;
    result = TMNX_ASSETS_FORMAT;
    if (size < ZIP_END || size > ZIP_MAX_SIZE)
        goto failed;
    tmp.guard.at = (uint32_t)size;
    uint32_t endAt = (uint32_t)size - ZIP_END;
    if (!nativeExact(&tmp.guard, endAt, end, sizeof(end))) {
        result = TMNX_ASSETS_UNREADABLE;
        goto failed;
    }
    uint32_t count = le16(end + 10);
    uint32_t centralLen = le32(end + 12), centralAt = le32(end + 16);
    /* Last 22 bytes exactly, single disk, no EOCD comment, ZIP64 locator,
       central signature, prepended payload or trailing junk. */
    if (le32(end) != UINT32_C(0x06054b50) || le16(end + 4) ||
        le16(end + 6) || le16(end + 8) != count || le16(end + 20) ||
        !count || count > ZIP_MAX_ENTRIES || centralLen > ZIP_MAX_CENTRAL ||
        centralLen < count * (ZIP_CENTRAL + 1u) ||
        !fits(centralAt, centralLen, endAt) || centralAt + centralLen != endAt)
        goto failed;
    tmp.entries = malloc(count * sizeof(*tmp.entries));
    if (!tmp.entries) {
        result = TMNX_ASSETS_MEMORY;
        goto failed;
    }
    uint32_t nameCapacity = centralLen - count * ZIP_CENTRAL;
    /* Large metadata still fits the fixed entry index; read rare/fallback
       names from the ZIP, never allocate the whole central directory. */
    if (nameCapacity <= ZIP_NAME_CACHE)
        tmp.names = malloc(nameCapacity);

    CentralReader r = {.file = &tmp.guard, .pos = centralAt, .end = endAt};
    uint32_t nextLocal = 0, nameUsed = 0;
    unsigned char name[ZIP_MAX_NAME], prev[ZIP_MAX_NAME];
    unsigned prevLen = 0;
    for (uint32_t i = 0; i < count; ++i) {
        unsigned char h[ZIP_CENTRAL];
        if (!fits(r.pos, sizeof(h), r.end))
            goto failed;
        if (!centralRead(&r, h, sizeof(h))) {
            result = TMNX_ASSETS_UNREADABLE;
            goto failed;
        }
        uint32_t localAt = le32(h + 42), bytes = le32(h + 24);
        unsigned needed = le16(h + 6), flags = le16(h + 8);
        unsigned n = le16(h + 28);
        uint32_t nameAt = r.pos;
        /* Only the shipped writer's contiguous, case-fold-sorted, classic
           stored members. No method flags, descriptors, extras, per-file
           comments, directory entries, links or multidisk/Zip64 fields. */
        unsigned origin = h[5], unixKind = le16(h + 40) & 0xf000u;
        if (le32(h) != UINT32_C(0x02014b50) || needed < 10 || needed > 20 ||
            (flags & ~ZIP_UTF8) || le16(h + 10) || le32(h + 20) != bytes ||
            !n || n > ZIP_MAX_NAME || le16(h + 30) || le16(h + 32) ||
            le16(h + 34) || (h[38] & 0x10) ||
            (origin == 3 && unixKind && unixKind != 0x8000u) ||
            !fits(nameAt, n, r.end) || !fits(nameUsed, n, nameCapacity) ||
            localAt != nextLocal || !fits(localAt, ZIP_LOCAL + n, centralAt))
            goto failed;
        uint32_t payload = localAt + ZIP_LOCAL + n;
        if (!fits(payload, bytes, centralAt))
            goto failed;
        if (!centralRead(&r, name, n)) {
            result = TMNX_ASSETS_UNREADABLE;
            goto failed;
        }
        if (!nameValid(name, n) || (prevLen && compareName(prev, prevLen, name, n) >= 0))
            goto failed;
        memcpy(prev, name, n);
        prevLen = n;
        if (tmp.names) {
            memcpy(tmp.names + nameUsed, name, n);
            nameAt = nameUsed;
        }
        tmp.entries[i] = (ZipEntry){localAt, bytes, nameAt, le32(h + 16),
                                   (uint16_t)n, (uint16_t)(needed | flags)};
        nameUsed += n;
        nextLocal = payload + bytes;
    }
    if (r.pos != endAt || nameUsed != nameCapacity || nextLocal != centralAt)
        goto failed;

    tmp.count = count;
    zip = tmp;                      /* Only the boot thread can publish. */
    return TMNX_ASSETS_OK;

failed:
    discard(&tmp);
    return result;
}

static const unsigned char *getName(NativeFile *f, uint32_t i, unsigned char *scratch)
{
    const ZipEntry *e = zip.entries + i;
    if (zip.names)
        return zip.names + e->nameAt;
    if (!nativeExact(f, e->nameAt, scratch, e->nameLen)) {
        errno = EIO;
        return NULL;
    }
    return scratch;
}

static bool searchFile(NativeFile *f)
{
    if (zip.names || nativeOpen(f))
        return true;
    errno = EIO;
    return false;
}

static bool lowerBound(NativeFile *f, const unsigned char *key, unsigned n,
                       uint32_t lo, uint32_t hi, uint32_t *at)
{
    unsigned char tmp[ZIP_MAX_NAME];
    while (lo < hi) {
        uint32_t middle = lo + (hi - lo) / 2u;
        const unsigned char *name = getName(f, middle, tmp);
        if (!name)
            return false;
        if (compareName(name, zip.entries[middle].nameLen, key, n) < 0)
            lo = middle + 1;
        else
            hi = middle;
    }
    *at = lo;
    return true;
}

/* 1 exact (name filled with exact case), 0 absent, -1 I/O error. */
static int exactName(NativeFile *f, const unsigned char *key, unsigned n,
                     uint32_t *slot, unsigned char *scratch)
{
    if (!lowerBound(f, key, n, 0, zip.count, slot))
        return -1;
    if (*slot == zip.count || zip.entries[*slot].nameLen != n)
        return 0;
    const unsigned char *name = getName(f, *slot, scratch);
    if (!name)
        return -1;
    if (compareName(key, n, name, n))
        return 0;
    if (name != scratch)
        memcpy(scratch, name, n);
    return 1;
}

TmnxAssetFile *tmnxAssetOpen(const char *path)
{
    unsigned char key[ZIP_MAX_NAME], name[ZIP_MAX_NAME];
    unsigned n;
    if (!pathKey(path, false, key, &n)) {
        errno = EINVAL;
        return NULL;
    }
    if (!zip.entries) {
        errno = ENOENT;
        return NULL;
    }
    NativeFile f = {.handle = INVALID_HANDLE_VALUE};
    TmnxAssetFile *view = NULL;
    int err = EIO;
    uint32_t slot;
    if (!searchFile(&f))
        goto failed;
    int match = exactName(&f, key, n, &slot, name);
    if (match <= 0) {
        if (!match) err = ENOENT;
        goto failed;
    }
    if (f.handle == INVALID_HANDLE_VALUE && !nativeOpen(&f))
        goto failed;
    const ZipEntry *e = zip.entries + slot;
    unsigned char h[ZIP_LOCAL + ZIP_MAX_NAME];
    if (!nativeExact(&f, e->localAt, h, ZIP_LOCAL + n))
        goto failed;
    unsigned needed = le16(h + 4), flags = le16(h + 6);
    if (le32(h) != UINT32_C(0x04034b50) || needed < 10 || needed > 20 ||
        (flags & ~ZIP_UTF8) || (needed | flags) != e->profile || le16(h + 8) ||
        le32(h + 14) != e->crc || le32(h + 18) != e->bytes ||
        le32(h + 22) != e->bytes || le16(h + 26) != n || le16(h + 28) ||
        memcmp(h + ZIP_LOCAL, name, n))
        goto failed;

    view = malloc(sizeof(*view));
    if (!view) {
        err = ENOMEM;
        goto failed;
    }
    view->native = f;
    view->dataAt = e->localAt + ZIP_LOCAL + n;
    view->bytes = e->bytes;
    view->pos = view->textAt = view->textLen = 0;
    view->error = false;
    return view;

failed:
    nativeClose(&f);
    errno = err;
    return NULL;
}

size_t tmnxAssetRead(void *dst, size_t size, size_t count, TmnxAssetFile *v)
{
    if (!size || !count)
        return 0;
    if (!v || !dst || count > SIZE_MAX / size) {
        if (v) v->error = true;
        errno = EINVAL;
        return 0;
    }
    size_t total = size * count;
    uint32_t remain = v->bytes - v->pos;
    uint32_t take = total > remain ? remain : (uint32_t)total;
    uint32_t done;
    if (!nativeRead(&v->native, v->dataAt + v->pos, dst, take, &done)) {
        v->error = true;
        errno = EIO;
    }
    v->pos += done;
    return done / size;
}

int tmnxAssetSeek(TmnxAssetFile *v, long offset, int whence)
{
    if (v && (whence == SEEK_SET || whence == SEEK_CUR || whence == SEEK_END)) {
        uint32_t base = whence == SEEK_SET ? 0 : whence == SEEK_CUR ? v->pos : v->bytes;
        if (offset >= -(long)base && offset <= (long)(v->bytes - base)) {
            v->pos = (uint32_t)((long)base + offset);
            return 0;
        }
    }
    errno = EINVAL;
    return -1;
}

long tmnxAssetTell(TmnxAssetFile *v)
{
    if (v) return (long)v->pos;
    errno = EINVAL;
    return -1;
}

int tmnxAssetGetc(TmnxAssetFile *v)
{
    if (!v) {
        errno = EINVAL;
        return EOF;
    }
    if (v->pos == v->bytes)
        return EOF;
    if (v->pos < v->textAt || v->pos - v->textAt >= v->textLen) {
        v->textAt = v->pos;
        uint32_t want = minU32(sizeof(v->text), v->bytes - v->pos);
        if (!nativeRead(&v->native, v->dataAt + v->pos, v->text, want, &v->textLen)) {
            v->error = true;
            errno = EIO;
        }
        if (!v->textLen)
            return EOF;
    }
    unsigned char c = v->text[v->pos - v->textAt];
    ++v->pos;
    return c;
}

char *tmnxAssetGets(char *dst, int cap, TmnxAssetFile *v)
{
    if (!dst || cap <= 0 || !v) {
        errno = EINVAL;
        return NULL;
    }
    int n = 0;
    while (n + 1 < cap) {
        int c = tmnxAssetGetc(v);
        if (c == EOF)
            break;
        dst[n++] = (char)c;
        if (c == '\n')
            break;
    }
    if (!n && cap > 1)
        return NULL;
    dst[n] = 0;
    return dst;
}

int tmnxAssetError(const TmnxAssetFile *v) { return !v || v->error; }

int tmnxAssetClose(TmnxAssetFile *v)
{
    if (!v) {
        errno = EINVAL;
        return EOF;
    }
    int result = nativeClose(&v->native);
    free(v);
    if (result) errno = EIO;
    return result ? EOF : 0;
}

/* The interval [prefix+"/", prefix+"0") includes exactly the descendants:
 * ASCII '/' and '0' are adjacent, independent of all other punctuation. */
static bool dirRange(NativeFile *f, unsigned char *key, unsigned len,
                     uint32_t *first, uint32_t *end)
{
    if (!len) {
        *first = 0;
        *end = zip.count;
        return true;
    }
    key[len] = '/';
    if (!lowerBound(f, key, len + 1, 0, zip.count, first))
        return false;
    key[len] = '0';
    return lowerBound(f, key, len + 1, *first, zip.count, end);
}

int tmnxAssetStat(const char *path, TmnxAssetInfo *info)
{
    unsigned char key[ZIP_MAX_NAME + 1], name[ZIP_MAX_NAME];
    unsigned n;
    if (!info || !pathKey(path, true, key, &n)) {
        errno = EINVAL;
        return -1;
    }
    if (!zip.entries) {
        errno = ENOENT;
        return -1;
    }
    NativeFile f = {.handle = INVALID_HANDLE_VALUE};
    if (!searchFile(&f))
        return -1;
    uint32_t i, end;
    int match = n ? exactName(&f, key, n, &i, name) : 0;
    const char *tail = assetTail(path);
    bool trailing = n && sep((unsigned char)tail[strlen(tail) - 1]);
    if (match > 0 && !trailing) {
        *info = (TmnxAssetInfo){zip.entries[i].bytes, false};
    } else if (match >= 0) {
        if (!dirRange(&f, key, n, &i, &end)) {
            match = -1;
        } else if (i < end && !match) {
            *info = (TmnxAssetInfo){0, true};
            match = 1;
        } else {
            match = 0;
        }
    }
    if (nativeClose(&f)) {
        errno = EIO;
        return -1;
    }
    if (!match) errno = ENOENT;
    return match > 0 ? 0 : -1;
}

TmnxAssetDir *tmnxAssetDirOpen(const char *path)
{
    unsigned char key[ZIP_MAX_NAME + 1], name[ZIP_MAX_NAME];
    unsigned n;
    if (!pathKey(path, true, key, &n)) {
        errno = EINVAL;
        return NULL;
    }
    if (!zip.entries) {
        errno = ENOENT;
        return NULL;
    }
    NativeFile f = {.handle = INVALID_HANDLE_VALUE};
    uint32_t first, end;
    int err = EIO;
    if (!searchFile(&f))
        goto failed;
    int match = n ? exactName(&f, key, n, &first, name) : 0;
    if (match < 0)
        goto failed;
    if (match > 0) {
        err = ENOTDIR;
        goto failed;
    }
    if (!dirRange(&f, key, n, &first, &end))
        goto failed;
    if (first == end) {
        err = ENOENT;
        goto failed;
    }
    TmnxAssetDir *dir = malloc(sizeof(*dir));
    if (!dir) {
        err = ENOMEM;
        goto failed;
    }
    *dir = (TmnxAssetDir){f, first, end, n ? n + 1 : 0};
    return dir;
failed:
    nativeClose(&f);
    errno = err;
    return NULL;
}

int tmnxAssetDirNext(TmnxAssetDir *d, TmnxAssetDirEntry *out)
{
    if (!d || !out) {
        errno = EINVAL;
        return -1;
    }
    if (d->next == d->end)
        return 0;
    unsigned char key[ZIP_MAX_NAME + 1];
    const unsigned char *name = getName(&d->native, d->next, key);
    if (!name)
        return -1;
    unsigned n = zip.entries[d->next].nameLen;
    if (d->prefixLen >= n) {
        errno = EIO;
        return -1;
    }
    unsigned stop = d->prefixLen;
    while (stop < n && name[stop] != '/')
        ++stop;
    bool directory = stop < n;
    unsigned len = stop - d->prefixLen;
    if (!len) {
        errno = EIO;
        return -1;
    }
    uint32_t next = d->next + 1;
    if (directory) {
        /* Skip all children of the directory, not just the immediate ones. */
        if (name != key)
            memcpy(key, name, stop);
        key[stop] = '0';
        if (!lowerBound(&d->native, key, stop + 1, next, d->end, &next))
            return -1;
        /* On the disk-backed route, getName already copied into key. Only
           key[stop] changed, outside the name slice sent to the caller. */
    }
    memcpy(out->name, name + d->prefixLen, len);
    out->name[len] = 0;
    out->directory = directory;
    d->next = next;
    return 1;
}

int tmnxAssetDirClose(TmnxAssetDir *dir)
{
    if (!dir) {
        errno = EINVAL;
        return -1;
    }
    int result = nativeClose(&dir->native);
    free(dir);
    if (result) errno = EIO;
    return result;
}
