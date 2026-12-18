#!/usr/bin/env bash
set -euo pipefail
: "${NXDK_DIR:?Pass directory of installed pinned nxdk}"
src=${MARVEL_FIXTURE_SOURCE:-.}
sdl=${SDL2_LIB:-/lib/x86_64-linux-gnu/libSDL2-2.0.so.0}
{ cat <<'HOST_PREFIX'
#define _GNU_SOURCE
#include <SDL.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int stage_fd=-1;
static bool nxIsDriveMounted(char letter) { return letter=='D' && stage_fd>=0; }
static void XVideoFlushFB(void) { }
static FILE *open_sidecar(const char *path,const char *mode)
{
    static const char prefix[]="D:\\marvel\\";
    static const char *const allowed[]={"frames.mvf","encounter.mvc","walk.mvw","walk_anim.mva","ground.mvg"};
    if (strcmp(mode,"rb") || strncmp(path,prefix,sizeof(prefix)-1)) { errno=EINVAL; return NULL; }
    const char *base=path+sizeof(prefix)-1;
    for (size_t i=0;i<sizeof(allowed)/sizeof(*allowed);i++) {
        if (strcmp(base,allowed[i])) continue;
        int fd=openat(stage_fd,base,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
        if (fd<0) return NULL;
        struct stat info;
        if (fstat(fd,&info)<0) { int e=errno; close(fd); errno=e; return NULL; }
        if (!S_ISREG(info.st_mode)) { close(fd); errno=EINVAL; return NULL; }
        FILE *stream=fdopen(fd,"rb");
        if (!stream) { int e=errno; close(fd); errno=e; }
        return stream;
    }
    errno=EINVAL;
    return NULL;
}
#define fopen open_sidecar
HOST_PREFIX
sed -E '/^#include <(hal\/debug.h|hal\/video.h|nxdk\/mount.h|windows.h)>$/d; /^static void present\(/,$d' "$src/nxdk_sprite_viewer.c"
sed -n '/^#include <errno.h>/,/^int main(void)/{ /^int main(void)/!p; }' "$src/nxdk_first_encounter.c"
cat <<'HOST_MAIN'

#undef fopen

typedef struct KeyState {
    bool direction_left, direction_right, x_held, tab_held;
    bool attack, swap_on, swap_off;
} KeyState;

static bool poll_input(KeyState *s,MarvelEncounterFixture *f)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type==SDL_QUIT) return false;
        if (e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_FOCUS_LOST) {
            *s=(KeyState){0}; f->input_buffer=0; continue;
        }
        if (e.type!=SDL_KEYDOWN && e.type!=SDL_KEYUP) continue;
        const bool down=e.type==SDL_KEYDOWN;
        if (e.key.repeat) continue;
        switch (e.key.keysym.sym) {
        case SDLK_ESCAPE: if(down) return false; break;
        case SDLK_LEFT: s->direction_left=down; break;
        case SDLK_RIGHT: s->direction_right=down; break;
        case SDLK_x:
            s->attack|=down && !s->x_held; s->x_held=down; break;
        case SDLK_TAB:
            s->swap_on|=down && !s->tab_held;
            s->swap_off|=!down && s->tab_held;
            s->tab_held=down;
            break;
        default: break;
        }
    }
    return true;
}

static bool send_key(SDL_Keycode key,bool down)
{
    SDL_Event e={0};
    e.type=down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.state=down ? SDL_PRESSED : SDL_RELEASED;
    e.key.keysym.sym=key;
    return SDL_PushEvent(&e)==1;
}

static bool send_quit(void)
{
    SDL_Event e={0}; e.type=SDL_QUIT;
    return SDL_PushEvent(&e)==1;
}

/* Exercise uses the live SDL event loop and fixed simulation clock.
 * The observed walk witness picks when to release, not where to place a hero. */
typedef struct Exercise {
    unsigned phase, since, hits, swaps, reads, moved_cap;
    size_t first_spider_pose, first_cap_pose;
    float target, cap_start;
    bool saw_spider_loop, saw_cap_loop, saw_cap_face_left;
} Exercise;

static bool exercise_input(Exercise *e,unsigned tick,const MarvelEncounterFixture *f,
                           MarvelFixtureWitness previous)
{
    const float x=f->team.heroes[f->team.active].x;
    if (tick>500) return false;
    switch (e->phase) {
    case 0:
        if (tick>=10) { e->phase++; return send_key(SDLK_RIGHT,true); }
        break;
    case 1:
        if (x>=e->target) { e->phase++; e->since=tick; return send_key(SDLK_RIGHT,false); }
        break;
    case 2:
        if (tick-e->since==15) { e->phase++; e->since=tick; return send_key(SDLK_x,true); }
        break;
    case 3:
        if (tick-e->since==20) {
            if (f->attack_id!=1 || e->hits!=1 || previous.attacking) return false;
            e->phase++; e->since=tick;
            return send_key(SDLK_x,false) && send_key(SDLK_TAB,true);
        }
        break;
    case 4:
        if (tick-e->since==4) {
            if (f->team.active!=0 || e->swaps) return false;
            e->phase++;
            return send_key(SDLK_TAB,false);
        }
        break;
    case 5:
        if (previous.swapped) {
            e->phase++; e->since=tick; e->cap_start=x;
            return send_key(SDLK_LEFT,true);
        }
        break;
    case 6:
        if (tick-e->since==20) {
            if (x>=e->cap_start-1.0f) return false;
            e->phase++; e->since=tick;
            return send_key(SDLK_LEFT,false);
        }
        break;
    case 7:
        if (tick-e->since==12) {
            e->phase++;
            return send_quit();
        }
        break;
    default: break;
    }
    return true;
}

int main(int argc,char **argv)
{
    if (argc<2 || argc>4) {
        fprintf(stderr,"Usage: host-encounter PRIVATE_MARVEL_DIR [--exercise] [--raw]\n"
                       "Keys: Left/Right walk, X attack, tap Tab swap, Esc exit.\n"
                       "--exercise injects a deterministic live SDL input tape.\n"
                       "--raw writes uncut 640x480 BGRA frames at 60 Hz to stdout.\n");
        return 2;
    }
    bool test=false, raw=false;
    for (int i=2;i<argc;i++) {
        if (!strcmp(argv[i],"--exercise")) test=true;
        else if (!strcmp(argv[i],"--raw")) raw=true;
        else return 2;
    }
    stage_fd=open(argv[1],O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
    if (stage_fd<0) { perror("private stage"); return 1; }
    int rc=1;
    Frame pages[MAX_FRAMES]={{0}};
    unsigned count=0;
    size_t attacks=0;
    MarvelEncounterFixture *f=NULL;
    WalkVisual art={0};
    uint32_t *ground=NULL;
    SDL_Window *window=NULL;
    SDL_Renderer *renderer=NULL;
    SDL_Texture *texture=NULL;
    static uint32_t pixels[SCREEN_W*SCREEN_H], rendered[SCREEN_W*SCREEN_H];
    const char *why=load_strip(pages,&count);
    if (why) { fprintf(stderr,"frames: %s\n",why); goto done; }
    f=open_encounter(count,&attacks);
    if (!f || open_walk(f)!=1 || !needs_walk_visual || !open_walk_visual(&art,attacks+4,count) ||
            open_ground(&ground)!=1) {
        fprintf(stderr,"valid private MVC1/MVW1/MVA1 plus MVG1 required for a complete host fixture\n");
        goto done;
    }
    if (SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)!=0) goto sdl_fail;
    window=SDL_CreateWindow("Marvel isolated first encounter  |  arrows / X / Tab / Esc",
            SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,SCREEN_W,SCREEN_H,0);
    if (!window) goto sdl_fail;
    renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    if (!renderer) goto sdl_fail;
    texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,SCREEN_W,SCREEN_H);
    if (!texture) goto sdl_fail;
    if (SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_NONE)!=0) goto sdl_fail;
    fprintf(stderr,"live SDL %s renderer; native fixture only, no enemy AI or Xbox boot\n",SDL_GetCurrentVideoDriver());

    const float dt=1.0f/60.0f;
    const uint64_t freq=SDL_GetPerformanceFrequency();
    if (!freq) goto done;
    const uint64_t base=SDL_GetPerformanceCounter();
    uint64_t next=0;
    KeyState keys={0};
    MarvelFixtureWitness w={0};
    Exercise ex={0};
    for (size_t i=0;i<f->count;i++)
        if (f->frames[i].has_attack)
            ex.target=(float)(f->config.victim_x+f->config.hurt_x-f->frames[i].x-f->frames[i].width+1);
    for (unsigned tick=0;;) {
        const uint64_t now=(SDL_GetPerformanceCounter()-base)*60;
        if (now<next) { SDL_Delay(1); continue; }
        /* Do not run a backlog of old input after suspension. */
        if (now-next>freq*4) next=now;
        next+=freq;
        if (test && !exercise_input(&ex,tick,f,w)) {
            fprintf(stderr,"exercise failed at tick %u phase %u (hero %u, x=%.2f, victim=%d)\n",
                    tick,ex.phase,f->team.active,(double)f->team.heroes[f->team.active].x,w.victim_hp);
            goto done;
        }
        if (!poll_input(&keys,f)) break;
        const int direction=(int)keys.direction_right-(int)keys.direction_left;
        if (!marvel_first_encounter_walk(f,direction,dt) ||
                !marvel_first_encounter_tick(f,dt,keys.attack,keys.swap_on,keys.tab_held,keys.swap_off,&w)) {
            fprintf(stderr,"native walk/tick rejected the live input\n"); goto done;
        }
        keys.attack=keys.swap_on=keys.swap_off=false;
        const size_t pose=walk_page(&art,w.active_hero,direction && !w.attacking && !w.swapped,dt);
        draw_encounter(pixels,pages,attacks,f,w,ground,pose);
        if (SDL_UpdateTexture(texture,NULL,pixels,SCREEN_W*4) || SDL_RenderCopy(renderer,texture,NULL,NULL))
            goto sdl_fail;
        if (test || raw) {
            if (SDL_RenderReadPixels(renderer,NULL,SDL_PIXELFORMAT_ARGB8888,rendered,SCREEN_W*4))
                goto sdl_fail;
            if (test) {
                if (memcmp(pixels,rendered,sizeof(pixels))) {
                    fprintf(stderr,"live SDL readback mismatch at tick %u\n",tick); goto done;
                }
                ex.reads++;
            }
            if (raw && fwrite(rendered,sizeof(rendered),1,stdout)!=1) { perror("raw output"); goto done; }
        }
        SDL_RenderPresent(renderer);
        if (test && !w.active_hero && pose) {
            if (!ex.first_spider_pose) ex.first_spider_pose=pose;
            if (pose!=ex.first_spider_pose) ex.saw_spider_loop=true;
        }
        if (test && w.active_hero && pose) {
            if (!ex.first_cap_pose) ex.first_cap_pose=pose;
            if (pose!=ex.first_cap_pose) ex.saw_cap_loop=true;
            ex.moved_cap++;
            ex.saw_cap_face_left|=f->team.heroes[w.active_hero].facing_left;
        }
        if (w.damage>0 || w.swapped)
            fprintf(stderr,"tick %u: active hero %u, harm %d, victim HP %d, swap %d, x %.3f\n",
                tick,w.active_hero,w.damage,w.victim_hp,(int)w.swapped,
                (double)f->team.heroes[w.active_hero].x);
        if (w.damage>0) ex.hits++;
        if (w.swapped) ex.swaps++;
        tick++;
    }
    if (raw && fflush(stdout)) { perror("raw flush"); goto done; }
    if (test) {
        if (ex.phase!=8 || ex.hits!=1 || ex.swaps!=1 || w.victim_hp>=100 ||
            w.active_hero!=1 || ex.reads<60 ||
            !ex.saw_spider_loop || !ex.saw_cap_loop || !ex.saw_cap_face_left) {
            fprintf(stderr,"exercise missing visible state (phase=%u, damaged=%u, swapped=%u, frames=%u, Spider/Cap=%d/%d)\n",
                    ex.phase,ex.hits,ex.swaps,ex.reads,ex.saw_spider_loop,ex.saw_cap_loop);
            goto done;
        }
        fprintf(stderr,"PASS: %u live SDL frames byte-matched; both walks animated, Cap mirrored, one hit, one release-swap\n",ex.reads);
    }
    rc=0; goto done;
sdl_fail:
    fprintf(stderr,"SDL: %s\n",SDL_GetError());
done:
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
    free(ground);
    marvel_first_encounter_destroy(f);
    for(size_t i=0;i<MAX_FRAMES;i++) free(pages[i].rgba);
    close(stage_fd);
    return rc;
}
HOST_MAIN
} | "${CLANG:-clang}" -I"$src" -I"$NXDK_DIR/lib/sdl/SDL2/include" -xc -std=c99 \
    -Wall -Wextra -Werror -O1 -fsanitize=undefined -fsanitize-trap=undefined -emit-llvm -S -o - - \
  | "${LLI:-lli}" -load="$sdl" - "$@"
