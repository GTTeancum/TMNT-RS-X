/* Explicit alternate XBE for local deterministic tape observation.
 * This file is never compiled by the ordinary pad launcher's build. */
#include <hal/debug.h>
#include <hal/video.h>
#include <nxdk/mount.h>
#include <windows.h>

#define OPENING_XBOX_NO_PAD
#include "opening_paint.h"
#include "opening_xbox_io.h"
#include "opening_terrain_io.h"
#include "opening_tape_probe.h"
#include "opening_private_config.inc"

#define ART_FILE "D:\\marvel\\opening.moa"
#define TERRAIN_FILE "D:\\marvel\\opening.mvq"
#define TAPE_FILE "D:\\marvel\\opening.mot"

static uint32_t picture[OPENING_PAINT_W*OPENING_PAINT_H];
static OpeningTerrainStorage terrain_storage;
static OpeningTape tape;
static OpeningTapeProbe probe;

static _Noreturn void hold(void) { for(;;) Sleep(100); }
static _Noreturn void fail_with(const char *why,unsigned tick)
{
    debugPrint("Opening MOT1: FAIL at tick %u: %s\n",tick,why);
    hold();
}

static void hash_message(const char *label,uint64_t expected,uint64_t actual)
{
    debugPrint("%s exp %08x%08x got %08x%08x\n",label,
        (unsigned)(expected>>32),(unsigned)expected,(unsigned)(actual>>32),(unsigned)actual);
}

static _Noreturn void bad_probe(OpeningProbeStatus status)
{
    unsigned tick=probe.next+1;
    switch(status) {
    case OPENING_PROBE_MISMATCH: {
        const OpeningTapeFrame *expected=&tape.frame[probe.next];
        debugPrint("Opening MOT1: first mismatch at tick %u\n",tick);
        if(expected->witness!=probe.actual_witness)
            hash_message("witness",expected->witness,probe.actual_witness);
        if(expected->pixels!=probe.actual_pixels)
            hash_message("pixels",expected->pixels,probe.actual_pixels);
        hold();
    }
    case OPENING_PROBE_BAD_WITNESS_ORDER: fail_with("native tick sequence",tick);
    case OPENING_PROBE_BAD_CAMERA_ORDER: fail_with("Done/release sequence",tick);
    case OPENING_PROBE_TOO_SHORT: fail_with("tape exhausted before release",tick);
    case OPENING_PROBE_TOO_LONG: fail_with("release before final sample",tick);
    default: fail_with("unexpected checker state",tick);
    }
}

int main(void)
{
    if(!XVideoSetMode(OPENING_XBOX_W,OPENING_XBOX_H,32,REFRESH_DEFAULT)) return 1;
    uint32_t *fb=(uint32_t *)XVideoGetFB();
    if(!fb) return 2;
    opening_xbox_clear(fb);
    XVideoFlushFB();
    if(!nxIsDriveMounted('D')) fail_with("test DVD not mounted",0);
    OpeningRuntimeConfig cfg=private_config;
    if(!cfg.continue_until_unlock||opening_terrain_cols!=OPENING_TAPE_WIDTH||
       !opening_terrain_load(TERRAIN_FILE,opening_terrain_cols,&terrain_storage,&cfg.terrain))
        fail_with("full MVQ3 config/terrain required",0);

    /* Open only these explicitly staged, immutable local proof inputs. */
    FILE *f=fopen(TAPE_FILE,"rb");
    if(!f) fail_with("missing private marvel/opening.mot",0);
    bool valid=opening_tape_read(f,&tape);
    if(fclose(f)||!valid) fail_with("invalid private MOT1 shape or EOF",0);
    f=fopen(ART_FILE,"rb");
    if(!f) fail_with("missing private marvel/opening.moa",0);
    Art *art=load_art(f,&cfg);
    if(fclose(f)||!art) fail_with("invalid private MOA1 art",0);
    OpeningRuntime *s=opening_runtime_create(&cfg);
    if(!s) fail_with("native runtime initialization",0);
    OpeningTapeClock clock=opening_probe_clock_start(GetTickCount());
    for(;;) {
        if(!opening_probe_clock_next(&clock,GetTickCount())) {Sleep(1);continue;}
        const unsigned tick=probe.next+1;
        if(probe.next>=tape.count) bad_probe(OPENING_PROBE_TOO_SHORT);
        OpeningInput in;
        if(!opening_tape_input(tape.frame[probe.next].buttons,&in))
            fail_with("invalid canonical input",tick);
        OpeningWitness w={0};
        if(!opening_runtime_tick(s,in,true,&w)) {
            const char *why=opening_runtime_error(s);
            fail_with(why?why:"native tick failed",tick);
        }
        if(!opening_paint_snapshot(picture,NULL,art,&w,&cfg.combat_camera))
            fail_with("unmapped native art",tick);
        opening_xbox_copy(fb,picture);
        XVideoFlushFB();
        OpeningProbeStatus status=opening_probe_compare(&probe,&tape,&w,opening_probe_framebuffer(fb));
        if(status==OPENING_PROBE_MORE) continue;
        if(status!=OPENING_PROBE_PASS) bad_probe(status);
        debugPrint("Opening MOT1: PASS %u ticks, Done %u, release %u\n",probe.next,probe.done_tick,w.tick);
        hash_message("final witness",tape.frame[probe.next-1].witness,probe.actual_witness);
        hash_message("final pixels",tape.frame[probe.next-1].pixels,probe.actual_pixels);
        opening_runtime_destroy(s);
        art_free(art);
        hold();
    }
}
