/* Standalone original Xbox renderer + one-controller bridge for the true
 * first Story _020 encounter. Assets are owner-staged outside this XBE. */
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <hal/debug.h>
#include <hal/video.h>
#include <nxdk/mount.h>
#include <windows.h>

#include "opening_paint.h"
#include "opening_xbox_io.h"
#include "opening_private_config.inc"

#define ART_FILE "D:\\marvel\\opening.moa"
#define TERRAIN_FILE "D:\\marvel\\opening.mvq"
static unsigned char terrain_bytes[OPENING_TERRAIN_FILE_SIZE];

static bool read_terrain(OpeningTerrain *out)
{
    FILE *f=fopen(TERRAIN_FILE,"rb");
    if (!f) return false;
    bool ok=fread(terrain_bytes,1,sizeof terrain_bytes,f)==sizeof terrain_bytes &&
        fgetc(f)==EOF && !ferror(f);
    if (fclose(f)) ok=false;
    return ok && opening_terrain_decode(out,terrain_bytes,sizeof terrain_bytes);
}
static uint32_t picture[OPENING_PAINT_W*OPENING_PAINT_H];

static void stop_with(const char *why)
{
    debugPrint("Marvel _020: %s\n",why);
    for(;;) Sleep(100);
}

static SDL_GameController *scan_pad(void)
{
    for (int i=0;i<SDL_NumJoysticks();++i) {
        if (!SDL_IsGameController(i)) continue;
        SDL_GameController *p=SDL_GameControllerOpen(i);
        if (p) return p;
    }
    return NULL;
}

static OpeningInput read_pad(OpeningXboxPad *gate,SDL_GameController *p)
{
    if (!p) return opening_xbox_input(gate,false,false,0,0,false,false,false,false);
    return opening_xbox_input(gate,true,SDL_GameControllerGetButton(p,SDL_CONTROLLER_BUTTON_X)!=0,
        SDL_GameControllerGetAxis(p,SDL_CONTROLLER_AXIS_LEFTX),
        SDL_GameControllerGetAxis(p,SDL_CONTROLLER_AXIS_LEFTY),
        SDL_GameControllerGetButton(p,SDL_CONTROLLER_BUTTON_DPAD_LEFT)!=0,
        SDL_GameControllerGetButton(p,SDL_CONTROLLER_BUTTON_DPAD_RIGHT)!=0,
        SDL_GameControllerGetButton(p,SDL_CONTROLLER_BUTTON_DPAD_UP)!=0,
        SDL_GameControllerGetButton(p,SDL_CONTROLLER_BUTTON_DPAD_DOWN)!=0);
}

int main(void)
{
    if (!XVideoSetMode(OPENING_XBOX_W,OPENING_XBOX_H,32,REFRESH_DEFAULT)) return 1;
    uint32_t *fb=(uint32_t *)XVideoGetFB();
    if (!fb) return 2;
    opening_xbox_clear(fb);
    XVideoFlushFB();

    OpeningRuntimeConfig cfg=private_config;
    if (!nxIsDriveMounted('D')) stop_with("DVD D: not mounted");
    if (!read_terrain(&cfg.terrain)) stop_with("missing or invalid private marvel/opening.mvq");
    FILE *f=fopen(ART_FILE,"rb");
    if (!f) stop_with("missing private marvel/opening.moa");
    Art *art=load_art(f,&cfg);
    if (fclose(f) || !art) stop_with("malformed or mismatched MOA1 art");
    OpeningRuntime *s=opening_runtime_create(&cfg);
    if (!s) stop_with("opening runtime initialization failed");
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_GAMECONTROLLER|SDL_INIT_TIMER))
        stop_with("controller/timer initialization failed");

    SDL_GameController *pad=NULL;
    static SDL_Event event;
    OpeningXboxPad gate={0};
    OpeningWitness w={0};
    uint32_t previous=SDL_GetTicks(),pad_retry=previous-250u;
    unsigned accum=1000;
    bool started=false;
    for (;;) {
        while(SDL_PollEvent(&event)) {}
        const uint32_t now=SDL_GetTicks(), delta=now-previous;
        previous=now;
        if (pad && !SDL_GameControllerGetAttached(pad)) {
            SDL_GameControllerClose(pad);
            pad=NULL;
            gate=(OpeningXboxPad){0};
        }
        if(!pad && now-pad_retry>=250u) {
            pad=scan_pad();
            pad_retry=now;
        }

        /* Fixed native 60 Hz ticks; cap catch-up to three ticks on a host
         * stall and do not accidentally turn repeated samples into edges. */
        accum+=(delta>50u?50u:delta)*60u;
        bool updated=false,finished=false;
        while (accum>=1000) {
            accum-=1000;
            const OpeningInput in=read_pad(&gate,pad);
            /* Require an armed controller before moving through the intro.
             * After start, a disconnect gives neutral and cannot press X. */
            started=started||gate.armed;
            if (!opening_runtime_tick(s,in,started,&w))
                stop_with(opening_runtime_error(s)?opening_runtime_error(s):"native tick failed");
            updated=true;
            finished=(!cfg.continue_after_wall && (w.transitions&OPENING_WAVE_CLEARED_BY_KO)!=0) || !w.player_hp;
            if (finished) break;
        }
        if (updated) {
            if (!opening_paint_snapshot(picture,NULL,art,&w,&cfg.combat_camera))
                stop_with("unmapped native opening pose");
            opening_xbox_copy(fb,picture);
            XVideoFlushFB();
        }
        if (finished) {
            /* Preserve the actual final pose, not a separate staged screen.
             * This native fixture doesn't implement the next authored row. */
            if (pad) SDL_GameControllerClose(pad);
            SDL_Quit();
            opening_runtime_destroy(s);
            art_free(art);
            for(;;) Sleep(100);
        }
        Sleep(2);
    }
}
