#!/usr/bin/env bash
set -euo pipefail
viewer=${1:-nxdk_sprite_viewer.c}
{ cat <<'STUBS'
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

enum { REFRESH_DEFAULT=0 };
static const uint8_t *fixture;
static size_t fixture_len, cursor;
static unsigned open_calls, close_calls, alloc_calls, alloc_live, flush_calls;
static unsigned fail_alloc_at;
static bool drive_ok=true, file_ok=true, fail_after_bytes=false;

static int nxIsDriveMounted(char letter)
{
    assert(letter=='D');
    return drive_ok;
}

static ssize_t mock_read(void *cookie, char *dest, size_t n)
{
    assert(cookie==&cursor);
    if (cursor==fixture_len && fail_after_bytes) {
        errno=EIO;
        return -1;
    }
    if (n>fixture_len-cursor) n=fixture_len-cursor;
    if (n) memcpy(dest,fixture+cursor,n);
    cursor+=n;
    return (ssize_t)n;
}

static int mock_close(void *cookie)
{
    assert(cookie==&cursor);
    ++close_calls;
    return 0;
}

static FILE *mock_open(const char *path,const char *mode)
{
    assert(!strcmp(path,"D:\\marvel\\frames.mvf"));
    assert(!strcmp(mode,"rb"));
    ++open_calls;
    cursor=0;
    if (!file_ok) return NULL;
    cookie_io_functions_t io={.read=mock_read,.close=mock_close};
    FILE *f=fopencookie(&cursor,mode,io);
    assert(f);
    return f;
}

static void *mock_malloc(size_t bytes)
{
    ++alloc_calls;
    if (fail_alloc_at && alloc_calls==fail_alloc_at) return NULL;
    void *p=malloc(bytes);
    assert(p);
    ++alloc_live;
    return p;
}

static void mock_free(void *p)
{
    if (p) {
        assert(alloc_live>0);
        --alloc_live;
    }
    free(p);
}

static int XVideoSetMode(int w,int h,int bpp,int refresh)
{ (void)w; (void)h; (void)bpp; (void)refresh; abort(); }
static unsigned char *XVideoGetFB(void) { abort(); }
static void XVideoWaitForVBlank(void) { abort(); }
static void XVideoFlushFB(void) { ++flush_calls; }
static void debugPrint(const char *format,...) { (void)format; abort(); }
static void Sleep(unsigned ms) { (void)ms; abort(); }

#define fopen mock_open
#define malloc mock_malloc
#define free mock_free
#define main never_enter_xbox_main
STUBS
sed -E '/^#include <(hal\/debug.h|hal\/video.h|nxdk\/mount.h|windows.h)>$/d' "$viewer"
cat <<'TEST'

#undef main
#undef free
#undef malloc
#undef fopen

static const uint8_t valid[]={
    'M','V','F','1', 2,0, 0,0,
    2,0, 2,0, 255,255, 1,0,
    0x11,0x22,0x33,255, 0x44,0x55,0x66,0,
    0x77,0x88,0x99,255, 0xab,0xcd,0xef,255,
    1,0, 1,0, 0,128, 255,127,
    0xfe,0x10,0x80,255
};

static unsigned accepted, rejected, render_checks;

static unsigned invoke(const uint8_t *bytes,size_t n,const char *want,Frame *f)
{
    assert(alloc_live==0);
    const unsigned prevclose=close_calls;
    const unsigned prevopen=open_calls;
    unsigned count=123456;
    fixture=bytes; fixture_len=n; cursor=0; alloc_calls=0;
    memset(f,0,MAX_FRAMES*sizeof(*f));
    const char *err=load_strip(f,&count);
    assert(open_calls-prevopen==(drive_ok ? 1u : 0u));
    assert(close_calls-prevclose==(drive_ok && file_ok ? 1u : 0u));
    if (want) {
        if (!err || strcmp(err,want)) {
            fprintf(stderr,"expected [%s], got [%s], at length %zu\n",
                    want, err ? err : "ok", n);
            abort();
        }
        assert(count==123456 && alloc_live==0);
        for (unsigned i=0;i<MAX_FRAMES;i++) assert(!f[i].rgba);
        ++rejected;
    } else {
        assert(!err && count>0 && count<=MAX_FRAMES && alloc_live==count);
        for (unsigned i=count;i<MAX_FRAMES;i++) assert(!f[i].rgba);
        ++accepted;
    }
    return count;
}

static void release(Frame *f)
{
    for (unsigned i=0;i<MAX_FRAMES;i++) mock_free(f[i].rgba);
    assert(!alloc_live);
}

static void corrupt(size_t offset,uint8_t value,const char *err)
{
    Frame f[MAX_FRAMES];
    uint8_t bytes[sizeof(valid)];
    memcpy(bytes,valid,sizeof(bytes));
    bytes[offset]=value;
    invoke(bytes,sizeof(bytes),err,f);
}

enum { CELLS=SCREEN_W*SCREEN_H, GUARDS=16 };
static uint32_t actual[CELLS+2*GUARDS], expected[CELLS];
static const uint32_t guard=0x3ed91a72u, background=0x8ac64210u;

static void setup_pixels(uint32_t fill)
{
    for (size_t i=0;i<CELLS+2*GUARDS;i++) actual[i]=guard;
    for (size_t i=0;i<CELLS;i++) expected[i]=fill;
}

static void check_pixels(void)
{
    for (size_t i=0;i<GUARDS;i++) {
        assert(actual[i]==guard);
        assert(actual[CELLS+GUARDS+i]==guard);
    }
    assert(memcmp(actual+GUARDS,expected,sizeof(expected))==0);
    ++render_checks;
}

static void paint_so_far(void)
{
    setup_pixels(background);
    memcpy(actual+GUARDS,expected,sizeof(expected));
}

int main(void)
{
    Frame f[MAX_FRAMES];
    drive_ok=false;
    invoke(valid,sizeof(valid),"D: missing",f);
    drive_ok=true; file_ok=false;
    invoke(valid,sizeof(valid),"cannot open " FRAME_FILE,f);
    file_ok=true;
    for (size_t n=0;n<sizeof(valid);n++) {
        const char *want=n<8 ? "invalid MVF1 header" :
                         n<16 ? "truncated frame header" :
                         n<32 ? "truncated RGBA pixels" :
                         n<40 ? "truncated frame header" :
                                "truncated RGBA pixels";
        invoke(valid,n,want,f);
    }
    corrupt(0,'m',"invalid MVF1 header");
    corrupt(4,0,"invalid MVF1 header");
    corrupt(4,33,"invalid MVF1 header");
    corrupt(5,1,"invalid MVF1 header");
    corrupt(6,1,"invalid MVF1 header");
    corrupt(7,1,"invalid MVF1 header");
    corrupt(8,0,"frame dimensions exceed limit");
    corrupt(8,161,"frame dimensions exceed limit");
    corrupt(9,1,"frame dimensions exceed limit");
    corrupt(10,0,"frame dimensions exceed limit");
    corrupt(10,161,"frame dimensions exceed limit");
    corrupt(11,1,"frame dimensions exceed limit");
    corrupt(32,0,"frame dimensions exceed limit");
    corrupt(19,1,"non-binary alpha outside fixture contract");
    corrupt(23,128,"non-binary alpha outside fixture contract");
    corrupt(43,254,"non-binary alpha outside fixture contract");

    uint8_t extra[sizeof(valid)+1];
    memcpy(extra,valid,sizeof(valid)); extra[sizeof(valid)]=0;
    invoke(extra,sizeof(extra),"unexpected trailing bytes or DVD read error",f);
    fail_after_bytes=true;
    invoke(valid,sizeof(valid),"unexpected trailing bytes or DVD read error",f);
    fail_after_bytes=false;
    fail_alloc_at=1;
    invoke(valid,sizeof(valid),"no sprite memory",f);
    fail_alloc_at=2;
    invoke(valid,sizeof(valid),"no sprite memory",f);
    fail_alloc_at=0;

    assert(invoke(valid,sizeof(valid),NULL,f)==2);
    assert(f[0].w==2 && f[0].h==2 && f[0].x==-1 && f[0].y==1);
    assert(f[1].w==1 && f[1].h==1 && f[1].x==-32768 && f[1].y==32767);
    assert(!memcmp(f[0].rgba,valid+16,16));
    assert(!memcmp(f[1].rgba,valid+40,4));

    /* Interior mapping, signed offsets, and alpha-0 pixel keeps background. */
    paint_so_far();
    expected[7*SCREEN_W+4]=0xff112233u;
    expected[8*SCREEN_W+4]=0xff778899u;
    expected[8*SCREEN_W+5]=0xffabcdefu;
    blit(actual+GUARDS,f,5,6);
    check_pixels();

    /* Both top and left are clipped; only lower-right opaque pixel remains. */
    paint_so_far();
    expected[0]=0xffabcdefu;
    blit(actual+GUARDS,f,0,-2);
    check_pixels();

    /* Both bottom and right are clipped; no row wrap. */
    paint_so_far();
    expected[CELLS-1]=0xff112233u;
    blit(actual+GUARDS,f,SCREEN_W,SCREEN_H-2);
    check_pixels();

    /* Tested every offscreen side, with coordinates including s16 extremes. */
    paint_so_far();
    blit(actual+GUARDS,f,-50,6);
    blit(actual+GUARDS,f,SCREEN_W+4,6);
    blit(actual+GUARDS,f,5,-20);
    blit(actual+GUARDS,f,5,SCREEN_H+16);
    blit(actual+GUARDS,f+1,0,0);
    check_pixels();

    /* Present performs full clear, centers sprite, and fences exactly once. */
    setup_pixels(0xff263240u);
    const size_t base=(SCREEN_H/2+41)*SCREEN_W+SCREEN_W/2-1;
    expected[base]=0xff112233u;
    expected[base+SCREEN_W]=0xff778899u;
    expected[base+SCREEN_W+1]=0xffabcdefu;
    assert(!flush_calls);
    present(actual+GUARDS,f,0);
    assert(flush_calls==1);
    check_pixels();
    release(f);

    /* Boundary accepted: exactly 32 frames with maximum w and h. */
    const size_t pixels=MAX_SIDE*MAX_SIDE*4;
    const size_t cap=8+MAX_FRAMES*(8+pixels);
    uint8_t *bound=calloc(cap,1);
    assert(bound);
    memcpy(bound,"MVF1",4); bound[4]=MAX_FRAMES;
    for (size_t i=0;i<MAX_FRAMES;i++) {
        uint8_t *h=bound+8+i*(8+pixels);
        h[0]=MAX_SIDE; h[2]=MAX_SIDE;
    }
    assert(invoke(bound,cap,NULL,f)==MAX_FRAMES);
    assert(f[MAX_FRAMES-1].w==MAX_SIDE && f[MAX_FRAMES-1].h==MAX_SIDE);
    release(f);
    free(bound);

    printf("MVF1 PASS: %u accepted, %u rejected, %u framebuffer comparisons\n",
           accepted,rejected,render_checks);
    return 0;
}
TEST
} | "${CLANG:-clang}" -xc -std=c99 -Wall -Wextra -Werror -O1 \
    -fsanitize=undefined -fsanitize-trap=undefined -emit-llvm -S -o - - \
  | "${LLI:-lli}" -
