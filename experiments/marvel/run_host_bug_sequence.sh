#!/usr/bin/env bash
set -euo pipefail
: "${NXDK_DIR:?Pass directory of installed pinned nxdk (SDL headers)}"
src=${MARVEL_FIXTURE_SOURCE:-.}
sdl=${SDL2_LIB:-/lib/x86_64-linux-gnu/libSDL2-2.0.so.0}
if [[ $# -lt 3 || $# -gt 4 ]]; then
    printf '%s\n' 'Usage: host-bug.sh OWNED.7z PRIVATE_FIXTURE.json PRIVATE_MARVEL_DIR [--raw]' >&2
    exit 2
fi
archive=$1 fixture=$2; shift 2
{ cat <<'HOST_PREFIX'
#define _GNU_SOURCE
#include <SDL.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int stage_fd=-1;
static bool nxIsDriveMounted(char letter) { return letter=='D' && stage_fd>=0; }
static FILE *open_sidecar(const char *path,const char *mode)
{
    static const char prefix[]="D:\\marvel\\";
    if (strcmp(mode,"rb") || strncmp(path,prefix,sizeof(prefix)-1)) { errno=EINVAL; return NULL; }
    const char *name=path+sizeof(prefix)-1;
    if (strcmp(name,"frames.mvf") && strcmp(name,"ground.mvg") && strcmp(name,"enemy_anim.mve")) {
        errno=EINVAL; return NULL;
    }
    int fd=openat(stage_fd,name,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if (fd<0) return NULL;
    struct stat st;
    if (fstat(fd,&st)<0) { int e=errno; close(fd); errno=e; return NULL; }
    if (!S_ISREG(st.st_mode)) { close(fd); errno=EINVAL; return NULL; }
    FILE *f=fdopen(fd,"rb");
    if (!f) { int e=errno; close(fd); errno=e; }
    return f;
}
#define fopen open_sidecar
HOST_PREFIX
sed -E '/^#include <(hal\/debug.h|hal\/video.h|nxdk\/mount.h|windows.h)>$/d; /^static void blit\(/,$d' "$src/nxdk_sprite_viewer.c"
cat <<'NATIVE'
#include "first_bug_sequence.c"
#include "bug_visual.c"
NATIVE
sed -n '/^enum { GROUND_W =/,/^static void meter/{ /^static void meter/!p; }' "$src/nxdk_first_encounter.c"
PYTHONPATH="$src${PYTHONPATH:+:$PYTHONPATH}" python3 -B - "$archive" "$fixture" <<'CONFIG'
import json
import math
from pathlib import Path
import sys

from recover_combat import get_many, read_anim
from recover_stage_backdrop import first_camera
from replay_bug_dropin import BUG_ANIM
from replay_combat_overlap import project
from replay_controlled_enemy import BUG, bug_walk_fields
from replay_ground_walk import SCENE, scene_actor_anchors

archive,fixture=map(Path,sys.argv[1:])
if not 0<fixture.stat().st_size<=1024*1024: raise ValueError("invalid private fixture size")
raw=get_many(archive,[SCENE,BUG,BUG_ANIM])
data=json.loads(fixture.read_text())
bug,hero=data["bug"],data["spider"]
anchors=scene_actor_anchors(raw[SCENE])
hx,hy,hz=anchors["PlayerSpawner"]["position"]
bx,by,bz=anchors["BugTrooperMelee_001"]["position"]
cx,cy,cz=first_camera(raw[SCENE])
if by!=hy or bz!=hz or hz!=0 or cz!=0 or not hx<bx: raise ValueError("unexpected authored lane")
speed,acceleration=bug_walk_fields(raw[BUG])
clips,_=read_anim(raw[BUG_ANIM])
name=bug["attack"]["normal"]["start"]
fall,land,strike=(clips[key]["frames"] for key in ("Fall","Land",name))
if (len(fall),len(land),len(strike))!=(2,3,6) or name!="Attack1":
    raise ValueError("unexpected authoring")
if [i for i,f in enumerate(strike) if f["attack_boxes"]]!=[3]: raise ValueError("unexpected strike")
strike_box=project(strike[3]["attack_boxes"][0][0],bug["attack"]["depth"],1,y=by,z=bz,facing_left=True)
target=project(hero["animations"]["Idle"]["frames"][0]["hurt_boxes"][0][0],(-8,8),2,x=hx,y=hy,z=hz)
def f32(x):
    if not math.isfinite(x): raise ValueError("nonfinite scene value")
    return float(x).hex()+"f"
def boxed(o):
    return "{"+", ".join(str(int(getattr(o,key))) if key not in ("world_y","depth_min","depth_max")
                         else f32(getattr(o,key)) for key,_ in o._fields_)+"}"
def times(rows):
    return "{"+", ".join(f32(f["duration_s"]) for f in rows)+"}"
damage=bug["attack"]["player_damage_override"] or bug["attack"]["base_damage"]
print("static const MarvelFirstBugConfig owned_cfg={",
      ", ".join(f32(q) for q in (bx,bz,hx,speed,acceleration,damage))+",",
      times(land)+",",times(strike)+",",boxed(strike_box)+",",boxed(target),"};")
print("static const float authored_fall[2]="+times(fall)+";")
for key,value in (("camera_x",cx),("camera_y",cy),("hero_y",hy),("bug_y",by)):
    print(f"static const float {key} = {f32(value)};")
CONFIG
cat <<'HOST_MAIN'

#undef fopen

static bool open_bug_art(MarvelBugArt *art,MarvelBugPage *raw,const Frame *frames,unsigned n)
{
    if (n!=BUG_TOTAL_PAGES) return false;
    for (unsigned i=0;i<n;i++) {
        raw[i]=(MarvelBugPage){frames[i].rgba,frames[i].w,frames[i].h};
        if (i>=BUG_BASE_PAGES && (frames[i].x || frames[i].y)) return false;
    }
    FILE *fp=open_sidecar("D:\\marvel\\enemy_anim.mve","rb");
    if (!fp) return false;
    uint8_t b[BUG_VISUAL_BYTES];
    bool ok=fread(b,1,sizeof(b),fp)==sizeof(b) && fgetc(fp)==EOF && !ferror(fp)
         && marvel_bug_art_read(art,b,sizeof(b),raw,n);
    fclose(fp);
    if (!ok) return false;
    for(unsigned j=0;j<BUG_VISUAL_ROWS;j++) {
        float expect=j<2 ? authored_fall[j] : j<5 ? owned_cfg.land[j-2] : owned_cfg.attack[j-5];
        if (art->rows[j].duration!=expect) return false;
    }
    return true;
}

static void draw_flat(uint32_t *arena,const Frame *s,int x,int y,bool left)
{
    int top=y+s->y, start=left ? x-s->x-(int)s->w : x+s->x;
    for (unsigned j=0;j<s->h;j++) {
        int dy=top+(int)j;
        if ((unsigned)dy>=GROUND_H) continue;
        for (unsigned i=0;i<s->w;i++) {
            int dx=start+(int)i;
            if ((unsigned)dx>=GROUND_W) continue;
            unsigned col=left ? s->w-1-i : i;
            const uint8_t *p=s->rgba+4*(j*s->w+col);
            if (p[3])
                arena[dy*GROUND_W+dx]=0xff000000u | (uint32_t)p[0]<<16 | (uint32_t)p[1]<<8 | p[2];
        }
    }
}

enum HostPhase { P_FALL,P_LAND,P_SETTLE,P_SEEK,P_ATTACK,P_DONE,P_COUNT };
static const char *const phase_name[P_COUNT]={"Fall","Land","Grounded settle (Idle art)","Seek (Idle art)","Attack1","Done (Idle art)"};
enum { HERO_IDLE=0,BUG_IDLE=6 };
static uint32_t fixed_scene[GROUND_W*GROUND_H], arena[GROUND_W*GROUND_H];
static uint32_t pixels[SCREEN_W*SCREEN_H], readback[SCREEN_W*SCREEN_H];

static unsigned raster_frame(const MarvelFirstBugWitness *w, enum HostPhase phase, unsigned row,
                           const Frame *frames,const MarvelBugPage *pages,const MarvelBugArt *art)
{
    memcpy(arena,fixed_scene,sizeof(arena));
    int x=(int)(w->x-camera_x), y=(int)(bug_y-camera_y-w->z);
    if (phase==P_SETTLE || phase==P_SEEK || phase==P_DONE)
        draw_flat(arena,&frames[BUG_IDLE],x,y,true);
    else if (!marvel_bug_art_draw(arena,GROUND_W,GROUND_H,pages,BUG_TOTAL_PAGES,art,row,x,y,true))
        return UINT32_MAX;
    unsigned visible=0;
    for (size_t i=0;i<GROUND_W*GROUND_H;i++) visible+=(arena[i]!=fixed_scene[i]);
    for (size_t i=0;i<SCREEN_W*SCREEN_H;i++) pixels[i]=0xff101219u;
    const int ox=(SCREEN_W-GROUND_W)/2, oy=(SCREEN_H-GROUND_H)/2;
    for (size_t j=0;j<GROUND_H;j++)
        memcpy(pixels+(oy+j)*SCREEN_W+ox,arena+j*GROUND_W,GROUND_W*sizeof(uint32_t));
    int hp=w->hero_hp<0 ? 0 : w->hero_hp>100 ? 100 : w->hero_hp;
    for (int yy=oy-18;yy<oy-10;yy++) for(int xx=0;xx<100;xx++)
        pixels[yy*SCREEN_W+ox+xx]=xx<hp ? 0xffd85163u : 0xff30313cu;
    return visible;
}

static uint64_t image_hash(const uint32_t *buf)
{
    uint64_t h=UINT64_C(14695981039346656037);
    for (size_t i=0;i<SCREEN_W*SCREEN_H;i++) {
        h^=buf[i];
        h*=UINT64_C(1099511628211);
    }
    return h;
}

int main(int argc,char **argv)
{
    if (argc<2 || argc>3 || (argc==3 && strcmp(argv[2],"--raw"))) {
        fprintf(stderr,"Usage: host-bug PRIVATE_MARVEL_DIR [--raw]\n"); return 2;
    }
    const bool output=argc==3;
    stage_fd=open(argv[1],O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
    if (stage_fd<0) { perror("private stage"); return 1; }
    int rc=1;
    Frame frames[MAX_FRAMES]={{0}};
    unsigned n=0;
    MarvelBugPage pages[BUG_TOTAL_PAGES]={{0}};
    MarvelBugArt art={0};
    uint32_t *ground=NULL;
    SDL_Window *window=NULL;
    SDL_Renderer *renderer=NULL;
    SDL_Texture *texture=NULL;

    const char *error=load_strip(frames,&n);
    if (error) { fprintf(stderr,"%s\n",error); goto done; }
    if (!open_bug_art(&art,pages,frames,n) || open_ground(&ground)!=1) {
        fprintf(stderr,"invalid owned MVE1 / ground / authored timings\n"); goto done;
    }
    MarvelFirstBug s;
    if (!marvel_first_bug_start(&s,&owned_cfg,51)) { fprintf(stderr,"native start failed\n"); goto done; }
    memcpy(fixed_scene,ground,sizeof(fixed_scene));
    draw_flat(fixed_scene,&frames[HERO_IDLE],(int)(owned_cfg.target_x-camera_x),(int)(hero_y-camera_y),false);
    if (SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)!=0) goto sdl_fail;
    window=SDL_CreateWindow("Marvel: isolated controlled Bug sequence (host)",SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,SCREEN_W,SCREEN_H,0);
    if (!window) goto sdl_fail;
    renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    if (!renderer) goto sdl_fail;
    texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,SCREEN_W,SCREEN_H);
    if (!texture || SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_NONE)) goto sdl_fail;
    fprintf(stderr,"SDL renderer=%s; fixed neutral Spider; Bug faces left; seek+done reuse authored Idle pose.\n",
            SDL_GetCurrentVideoDriver());

    const uint64_t freq=SDL_GetPerformanceFrequency(), base=SDL_GetPerformanceCounter();
    uint64_t next=0, sequence=UINT64_C(0xcbf29ce484222325);
    if (!freq) goto done;
    const float dt=1.0f/60.0f;
    float fall_left=authored_fall[0];
    size_t fall=0;
    unsigned images=0,ticks=0,entries=0,hits=0,duplicates=0;
    unsigned masks[P_COUNT]={0}, frames_by_phase[P_COUNT]={0}, nonempty[P_COUNT]={0};
    unsigned first_visible=UINT32_MAX;
    enum HostPhase old_phase=P_COUNT;
    uint64_t hashes[180];
    MarvelFirstBugWitness w={0};
    for (;ticks<180;) {
        uint64_t now=(SDL_GetPerformanceCounter()-base)*60;
        if (now<next) { SDL_Delay(1); continue; }
        /* Report real elapsed time, drop no simulation frames on host stalls. */
        if(now-next>freq*4) next=now;
        next+=freq;
        SDL_Event event;
        while(SDL_PollEvent(&event))
            if(event.type==SDL_QUIT || (event.type==SDL_KEYDOWN && event.key.keysym.sym==SDLK_ESCAPE))
                goto done;
        if (!marvel_first_bug_tick(&s,&w)) { fprintf(stderr,"native tick failed\n"); goto done; }
        ticks++;
        enum HostPhase p=P_COUNT;
        unsigned row=0,logical=0;
        if (w.phase==MARVEL_BUG_DROP && w.drop_phase==MARVEL_DROP_FALL) {
            p=P_FALL;row=logical=(unsigned)fall;
            enum MarvelFrameStep adv=marvel_step_forward(authored_fall,2,&fall,&fall_left,dt,1.0f);
            if(adv==MARVEL_FRAME_INVALID) goto done;
            if(adv==MARVEL_FRAME_END) { fall=0;fall_left=authored_fall[0]; }
        } else if(w.phase==MARVEL_BUG_DROP && w.drop_phase==MARVEL_DROP_LAND) {
            if(w.frame>=3) goto done;
            p=P_LAND;logical=(unsigned)w.frame;row=2+logical;
        } else if(w.phase==MARVEL_BUG_DROP && w.drop_phase==MARVEL_DROP_IDLE) p=P_SETTLE;
        else if(w.phase==MARVEL_BUG_SEEK) p=P_SEEK;
        else if(w.phase==MARVEL_BUG_ATTACK) {
            if(w.frame>=6) goto done;
            p=P_ATTACK;logical=(unsigned)w.frame;row=5+logical;
        } else if(w.phase==MARVEL_BUG_DONE) p=P_DONE;
        else goto done;
        const unsigned visible=raster_frame(&w,p,row,frames,pages,&art);
        if(visible==UINT32_MAX) goto done;
        if(SDL_UpdateTexture(texture,NULL,pixels,SCREEN_W*4) || SDL_RenderCopy(renderer,texture,NULL,NULL)
                || SDL_RenderReadPixels(renderer,NULL,SDL_PIXELFORMAT_ARGB8888,readback,SCREEN_W*4))
            goto sdl_fail;
        if(memcmp(readback,pixels,sizeof(readback))) { fprintf(stderr,"renderer readback mismatch\n"); goto done; }
        SDL_RenderPresent(renderer);
        if(output && fwrite(readback,sizeof(readback),1,stdout)!=1) { perror("raw output"); goto done; }
        uint64_t h=image_hash(readback);
        hashes[images++]=h;
        sequence^=h; sequence*=UINT64_C(1099511628211);
        if(visible && first_visible==UINT32_MAX) first_visible=ticks;
        masks[p]|=1u<<logical; frames_by_phase[p]++;
        nonempty[p]+=visible>0;
        entries+=w.combat_entered; duplicates+=w.duplicate; hits+=w.harm>0;
        if(p!=old_phase || w.harm)
            fprintf(stderr,"tick=%u %s frame=%u x=%.3f z=%.3f hp=%d damage=%d Bug pixels=%u hash=%016" PRIx64 "\n",
                    ticks,phase_name[p],logical,(double)w.x,(double)w.z,w.hero_hp,w.harm,visible,h);
        old_phase=p;
        if(p==P_DONE) break;
    }
    if(output && fflush(stdout)) { perror("raw flush"); goto done; }
    if(ticks!=119 || s.phase!=MARVEL_BUG_DONE || entries!=1 || hits!=1 || duplicates!=2 || w.hero_hp!=41
           || masks[P_FALL]!=3 || masks[P_LAND]!=7 || masks[P_ATTACK]!=63 ||
           first_visible==UINT32_MAX || nonempty[P_SEEK]!=frames_by_phase[P_SEEK] ||
           nonempty[P_LAND]!=frames_by_phase[P_LAND] || nonempty[P_ATTACK]!=frames_by_phase[P_ATTACK] ||
           nonempty[P_FALL]>=frames_by_phase[P_FALL]) {
        fprintf(stderr,"sequence witness mismatch: ticks=%u entry=%u hits=%u duplicates=%u HP=%d masks=%u/%u/%u\n",
             ticks,entries,hits,duplicates,w.hero_hp,masks[P_FALL],masks[P_LAND],masks[P_ATTACK]);
        goto done;
    }
    unsigned distinct=0;
    for(unsigned i=0;i<images;i++) {
        bool appeared=false;
        for(unsigned j=0;j<i;j++) if(hashes[i]==hashes[j]) appeared=true;
        distinct+=!appeared;
    }
    for(unsigned i=0;i<P_COUNT;i++)
        fprintf(stderr,"%s: %u live frames, %u Bug-visible.\n",phase_name[i],frames_by_phase[i],nonempty[i]);
    fprintf(stderr,"PASS: %u byte-matched live SDL frames, %u distinct hashes, first Bug pixels tick %u, "
         "rolling hash %016" PRIx64 ", elapsed %.3fs.\n",
         images,distinct,first_visible,sequence,(double)(SDL_GetPerformanceCounter()-base)/(double)freq);
    rc=0; goto done;
sdl_fail:
    fprintf(stderr,"SDL: %s\n",SDL_GetError());
done:
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
    free(ground);
    for(size_t i=0;i<MAX_FRAMES;i++) free(frames[i].rgba);
    close(stage_fd);
    return rc;
}
HOST_MAIN
} | "${CLANG:-clang}" -I"$src" -I"$NXDK_DIR/lib/sdl/SDL2/include" -xc -std=c99 \
    -Wall -Wextra -Werror -O1 -fsanitize=undefined -fsanitize-trap=undefined -emit-llvm -S -o - - \
  | "${LLI:-lli}" -load="$sdl" - "$@"
