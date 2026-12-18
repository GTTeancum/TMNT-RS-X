#!/usr/bin/env bash
set -euo pipefail
src=${1:-.}
strict=${STRICT_GROUND_OPEN:-1}
opts=()
if [[ $strict == 1 ]]; then opts+=(-DSTRICT_GROUND_OPEN); fi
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
enum { MAX_FRAMES = 32 };

static const uint8_t *fixture;
static size_t fixture_len, cursor;
static unsigned open_calls, close_calls, alloc_live;
static int open_errno;
static bool read_error_at_end, fail_alloc;
static const char *expected_path;

static ssize_t mock_read(void *cookie, char *dst, size_t n)
{
    assert(cookie==&cursor);
    if (cursor==fixture_len && read_error_at_end) {
        errno=EIO;
        return -1;
    }
    if (n>fixture_len-cursor) n=fixture_len-cursor;
    if (n) memcpy(dst,fixture+cursor,n);
    cursor+=n;
    return (ssize_t)n;
}
static int mock_close(void *cookie)
{
    assert(cookie==&cursor);
    ++close_calls;
    return 0;
}
static FILE *mock_fopen(const char *path,const char *mode)
{
    assert(!strcmp(path,expected_path) && !strcmp(mode,"rb"));
    ++open_calls;
    cursor=0;
    if (open_errno) {
        errno=open_errno;
        return NULL;
    }
    cookie_io_functions_t io={.read=mock_read,.close=mock_close};
    FILE *f=fopencookie(&cursor,mode,io);
    assert(f);
    return f;
}
static void *mock_malloc(size_t n)
{
    if (fail_alloc) return NULL;
    void *p=malloc(n);
    assert(p);
    ++alloc_live;
    return p;
}
static void *mock_calloc(size_t n,size_t m)
{
    if (fail_alloc) return NULL;
    void *p=calloc(n,m);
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

#define fopen mock_fopen
#define malloc mock_malloc
#define calloc mock_calloc
#define free mock_free
#include "first_encounter_core.c"
STUBS
sed -n '/^static unsigned u16le/,/^}/p' "$src/nxdk_sprite_viewer.c"
sed -n '/^#define SCENE_FILE/,/^static void meter/{ /^static void meter/!p; }' "$src/nxdk_first_encounter.c"
cat <<'TEST'

#undef free
#undef calloc
#undef malloc
#undef fopen

static void set_u16(uint8_t *p,unsigned v) { p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); }
static void set_u32(uint8_t *p,uint32_t v)
{
    for (unsigned i=0;i<4;i++) p[i]=(uint8_t)(v>>(8*i));
}
static void set_i32(uint8_t *p,int32_t v) { set_u32(p,(uint32_t)v); }
static void set_f32(uint8_t *p,float v)
{
    uint32_t vbits;
    memcpy(&vbits,&v,4);
    set_u32(p,vbits);
}

enum { MVC_HEAD=60,MVC_FRAME=24,MVC_CAP=MVC_HEAD+28*MVC_FRAME };
static uint8_t mvc[MVC_CAP+1];
static uint8_t mvg[8+GROUND_W*GROUND_H*4+1];
static unsigned mvc_pass,mvc_reject,mvg_pass,mvg_reject,mvg_absent;

static size_t make_mvc(unsigned n)
{
    assert(n>0 && n<=28);
    memset(mvc,0,sizeof(mvc));
    memcpy(mvc,"MVC1",4);
    set_u16(mvc+4,n);
    set_i32(mvc+8,186); set_i32(mvc+12,123);
    set_i32(mvc+16,-13); set_i32(mvc+20,-22);
    set_i32(mvc+24,44); set_i32(mvc+28,42);
    set_f32(mvc+32,-6.0f); set_f32(mvc+36,5.5f);
    set_f32(mvc+40,-8.75f); set_f32(mvc+44,4.5f);
    set_f32(mvc+48,12.0f); set_f32(mvc+52,0.25f); set_i32(mvc+56,1);
    for (unsigned i=0;i<n;i++) {
        uint8_t *p=mvc+MVC_HEAD+i*MVC_FRAME;
        set_f32(p,0.0625f);
        if (i==n-1) {
            set_i32(p+4,-2); set_i32(p+8,-4);
            set_i32(p+12,52); set_i32(p+16,16); set_u32(p+20,1);
        }
    }
    return MVC_HEAD+n*MVC_FRAME;
}

static void check_mvc(size_t n,unsigned pages,bool good)
{
    assert(!alloc_live);
    const unsigned before_open=open_calls,before_close=close_calls;
    fixture=mvc; fixture_len=n; expected_path=SCENE_FILE;
    size_t attacks=513;
    MarvelEncounterFixture *f=open_encounter(pages,&attacks);
    assert(open_calls==before_open+1);
    assert(close_calls==before_close+(open_errno ? 0 : 1));
    if (good) {
        assert(f && alloc_live==1);
        assert(attacks==pages-4 && f->count==attacks);
        assert(f->config.victim_x==186 && f->config.victim_y==123);
        assert(f->config.hurt_x==-13 && f->config.hurt_y==-22);
        assert(f->config.hurt_w==44 && f->config.hurt_h==42);
        assert(f->config.attacker_depth_min==-6.0f && f->config.attacker_depth_max==5.5f);
        assert(f->config.victim_depth_min==-8.75f && f->config.victim_depth_max==4.5f);
        assert(f->config.neutral_damage==12.0f && f->config.swap_buffer==0.25f);
        assert(f->config.swap_cost==1);
        assert(f->frames[attacks-1].has_attack && f->frames[attacks-1].x==-2 &&
               f->frames[attacks-1].y==-4 && f->frames[attacks-1].width==52 &&
               f->frames[attacks-1].height==16 && f->frames[attacks-1].duration==0.0625f);
        ++mvc_pass;
        marvel_first_encounter_destroy(f);
    } else {
        assert(!f && attacks==513);
        ++mvc_reject;
    }
    assert(!alloc_live);
}

static size_t make_mvg(void)
{
    memset(mvg,0,sizeof(mvg));
    memcpy(mvg,"MVG1",4);
    set_u16(mvg+4,GROUND_W); set_u16(mvg+6,GROUND_H);
    for (size_t i=0;i<(size_t)GROUND_W*GROUND_H;i++) {
        uint8_t *p=mvg+8+4*i;
        p[0]=(uint8_t)(i%251);
        p[1]=(uint8_t)((i/7+17)%253);
        p[2]=(uint8_t)((i/19+89)%255);
        p[3]=255;
    }
    return sizeof(mvg)-1;
}

static void check_mvg(size_t n,int outcome)
{
    assert(!alloc_live);
    const unsigned before_open=open_calls,before_close=close_calls;
    fixture=mvg; fixture_len=n; expected_path=GROUND_FILE;
    uint32_t untouched=0xfbaacddeu, *out=&untouched;
    assert(open_ground(&out)==outcome);
    assert(open_calls==before_open+1);
    assert(close_calls==before_close+(open_errno ? 0 : 1));
    if (outcome==1) {
        assert(out!=&untouched && alloc_live==1);
        for (size_t i=0;i<(size_t)GROUND_W*GROUND_H;i++) {
            const uint32_t q=0xff000000u | (uint32_t)(i%251)<<16 |
                             (uint32_t)((i/7+17)%253)<<8 | (uint32_t)((i/19+89)%255);
            assert(out[i]==q);
        }
        ++mvg_pass;
        mock_free(out);
    } else {
        assert(out==&untouched && untouched==0xfbaacddeu);
        if (outcome<0) ++mvg_reject;
        else ++mvg_absent;
    }
    assert(!alloc_live);
}

static void check_walk(uint8_t *bytes, size_t n, int expected)
{
    MarvelEncounterFixture f = {0};
    fixture=bytes; fixture_len=n; expected_path=WALK_FILE;
    const unsigned before_open=open_calls,before_close=close_calls;
    assert(open_walk(&f)==expected);
    assert(open_calls==before_open+1);
    assert(close_calls==before_close+(open_errno ? 0 : 1));
    if (expected==1) {
        assert(f.walk_enabled && f.walk.start_x==160 && f.walk.victim_x==304);
        assert(f.team.heroes[0].x==160.0f && f.team.heroes[0].y==209.0f);
        assert(f.walk.speed[0]==200.0f && f.walk.speed[1]==150.0f);
    } else {
        assert(!f.walk_enabled);
    }
}

int main(void)
{
    size_t n=make_mvc(2);
    check_mvc(n,6,true);
    check_mvc(n,5,false);
    check_mvc(n,7,false);
    for (size_t i=0;i<n;i++) check_mvc(i,6,false);
    check_mvc(n+1,6,false);
    read_error_at_end=true; check_mvc(n,6,false); read_error_at_end=false;
    open_errno=ENOENT; check_mvc(n,6,false); open_errno=0;
    fail_alloc=true; check_mvc(n,6,false); fail_alloc=false;
    mvc[0]='m'; check_mvc(n,6,false); mvc[0]='M';
    mvc[6]=1; check_mvc(n,6,false); mvc[6]=0;
    set_u16(mvc+4,0); check_mvc(n,4,false);
    set_u16(mvc+4,29); check_mvc(n,33,false);
    set_u16(mvc+4,2);
    set_u32(mvc+MVC_HEAD+MVC_FRAME+20,0); check_mvc(n,6,false);
    set_u32(mvc+MVC_HEAD+MVC_FRAME+20,2); check_mvc(n,6,false);
    set_u32(mvc+MVC_HEAD+MVC_FRAME+20,1);
    set_u32(mvc+MVC_HEAD+20,1); check_mvc(n,6,false);
    set_u32(mvc+MVC_HEAD+20,0);
    set_f32(mvc+MVC_HEAD,0.0f); check_mvc(n,6,false);
    set_u32(mvc+MVC_HEAD,0x7fc00000u); check_mvc(n,6,false);
    set_f32(mvc+MVC_HEAD,0.0625f);
    set_i32(mvc+MVC_HEAD+MVC_FRAME+12,0); check_mvc(n,6,false);
    set_i32(mvc+MVC_HEAD+MVC_FRAME+12,52);
    set_i32(mvc+56,-1); check_mvc(n,6,false);
    n=make_mvc(28); check_mvc(n,32,true);

    n=make_mvg();
    check_mvg(n,1);
    open_errno=ENOENT; check_mvg(n,0);
#ifdef STRICT_GROUND_OPEN
    open_errno=EACCES; check_mvg(n,-1);
    open_errno=EIO; check_mvg(n,-1);
#else
    open_errno=EACCES; check_mvg(n,0);
    open_errno=EIO; check_mvg(n,0);
    puts("MVG1 BUG: inaccessible and I/O-open failure silently select absent-file fallback");
#endif
    open_errno=0;
    for (size_t i=0;i<8;i++) check_mvg(i,-1);
    check_mvg(8,-1); check_mvg(9,-1);
    check_mvg(8+GROUND_W*4-1,-1);
    check_mvg(8+GROUND_W*4,-1);
    check_mvg(n-1,-1); check_mvg(n+1,-1);
    mvg[0]='m'; check_mvg(n,-1); mvg[0]='M';
    set_u16(mvg+4,GROUND_W-1); check_mvg(n,-1); set_u16(mvg+4,GROUND_W);
    set_u16(mvg+6,GROUND_H+1); check_mvg(n,-1); set_u16(mvg+6,GROUND_H);
    mvg[11]=0; check_mvg(n,-1); mvg[11]=255;
    mvg[n-1]=254; check_mvg(n,-1); mvg[n-1]=255;
    read_error_at_end=true; check_mvg(n,-1); read_error_at_end=false;
    fail_alloc=true; check_mvg(n,-1); fail_alloc=false;

    uint8_t walk[41]={0};
    memcpy(walk,"MVW1",4); set_u16(walk+4,1);
    set_i32(walk+8,160); set_i32(walk+12,209);
    set_i32(walk+16,304); set_i32(walk+20,209);
    set_f32(walk+24,200); set_f32(walk+28,150);
    set_f32(walk+32,1600); set_f32(walk+36,1600);
    check_walk(walk,40,1);
    for (size_t i=0;i<40;i++) check_walk(walk,i,-1);
    check_walk(walk,41,-1);
    set_u16(walk+4,2); check_walk(walk,40,-1); set_u16(walk+4,1);
    set_i32(walk+16,480); check_walk(walk,40,-1); set_i32(walk+16,304);
    set_f32(walk+24,0); check_walk(walk,40,-1); set_f32(walk+24,200);
    open_errno=EACCES; check_walk(walk,40,-1);
    open_errno=ENOENT; check_walk(walk,40,0); open_errno=0;
    puts("MVW1: 1 accepted, 45 rejected, 1 fallback.");

    size_t nvisual=make_mvc(2);
    set_u16(mvc+6,1);
    fixture=mvc; fixture_len=nvisual; expected_path=SCENE_FILE;
    size_t attack_count=0;
    MarvelEncounterFixture *visual=open_encounter(11,&attack_count);
    assert(visual && needs_walk_visual && attack_count==2);
    marvel_first_encounter_destroy(visual);
    assert(!alloc_live);
    uint8_t walk_visual[33]={0};
    memcpy(walk_visual,"MVA1",4);
    set_u16(walk_visual+4,1); set_u16(walk_visual+6,2);
    set_u16(walk_visual+8,1); set_u16(walk_visual+10,1);
    for (unsigned i=0;i<5;++i) set_f32(walk_visual+12+4*i,0.25f);
    fixture=walk_visual; fixture_len=32; expected_path=WALK_ANIM_FILE;
    WalkVisual pose={0};
    assert(open_walk_visual(&pose,6,11));
    assert(pose.page[0]==6 && pose.page[1]==7 && pose.page[2]==9 && pose.page[3]==10);
    assert(walk_page(&pose,0,true,0.125f)==6);
    assert(walk_page(&pose,0,true,0.125f)==6);
    assert(walk_page(&pose,0,true,0.25f)==7);
    assert(walk_page(&pose,0,true,0.25f)==8);
    assert(walk_page(&pose,0,true,0.25f)==7);
    assert(walk_page(&pose,1,true,0.25f)==9);
    assert(walk_page(&pose,1,true,0.25f)==10);
    assert(walk_page(&pose,1,false,0.25f)==0);
    for (size_t prefix=0;prefix<32;++prefix) {
        fixture_len=prefix;
        assert(!open_walk_visual(&pose,6,11));
    }
    fixture_len=33; assert(!open_walk_visual(&pose,6,11));
    fixture_len=32; assert(!open_walk_visual(&pose,6,12));
    set_f32(walk_visual+12,0.0f); assert(!open_walk_visual(&pose,6,11));
    puts("MVA1: accepted exact visual layout, 35 rejects, verified start/loop/reserve/release pages.");


    printf("MVC1: %u accepted, %u rejected; MVG1: %u accepted, %u rejected, %u fallback; checked %u opaque ARGB pixels\n",
           mvc_pass,mvc_reject,mvg_pass,mvg_reject,mvg_absent,GROUND_W*GROUND_H);
    return 0;
}
TEST
} | "${CLANG:-clang}" -I"$src" "${opts[@]}" -xc -std=c99 -Wall -Wextra -Werror -O1 \
    -fsanitize=undefined -fsanitize-trap=undefined -emit-llvm -S -o - - \
  | "${LLI:-lli}" -
