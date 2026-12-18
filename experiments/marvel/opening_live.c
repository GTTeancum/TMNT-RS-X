/* Host-only live presentation of the true _020 native opening runtime.
 * Simulation and asset pixels stay separate. Not the original cutscene/HUD. */
#include "opening_runtime.h"
#ifndef OPENING_CONFIG_FROM_PIPE
#include "opening_private_config.inc"
#endif

#include <SDL.h>
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W=480, H=270, NPOSE=16, MAX_TICKS=2500 };
typedef struct Sprite { unsigned w,h; int x,y; unsigned char *rgba; } Sprite;
typedef struct Clip { unsigned count; Sprite frames[OPENING_CLIP_LIMIT]; } Clip;
typedef struct Art { uint32_t ground[W*H]; Clip clips[NPOSE]; } Art;
typedef struct Keys { bool k[5],p[5], tap, stop; } Keys;
enum { LEFT, RIGHT, UP, DOWN, ATTACK };
static uint32_t pixels[W*H], readback[W*H];
static uint64_t seen[MAX_TICKS];

static uint16_t u16(const unsigned char *b)
{
    return (uint16_t)(b[0] | b[1] << 8);
}
static int s16(const unsigned char *b)
{
    unsigned u=u16(b);
    return u>=32768 ? (int)u-65536 : (int)u;
}
static float f32(const unsigned char *b)
{
    uint32_t v=b[0] | (uint32_t)b[1]<<8 | (uint32_t)b[2]<<16 | (uint32_t)b[3]<<24;
    float f;
    memcpy(&f,&v,sizeof f);
    return f;
}
static uint32_t rgba(const unsigned char *p)
{
    return UINT32_C(0xff000000) | (uint32_t)p[0]<<16 | (uint32_t)p[1]<<8 | p[2];
}
static bool exact(FILE *f, void *out, size_t n) { return fread(out,1,n,f)==n; }

static void art_free(Art *a)
{
    if (!a) return;
    for(unsigned c=0;c<NPOSE;++c)
        for(unsigned j=0;j<OPENING_CLIP_LIMIT;++j) free(a->clips[c].frames[j].rgba);
    free(a);
}

static Art *load_art(FILE *f, const OpeningRuntimeConfig *cfg)
{
    const OpeningClip *cc[]={&cfg->hero_idle,&cfg->hero_light,&cfg->hero_hurt,
        &cfg->bug_idle,&cfg->bug_light,&cfg->bug_hurt,
        &cfg->wall_clips[1],&cfg->wall_clips[2],&cfg->wall_clips[3],
        &cfg->wall_clips[4],&cfg->wall_clips[5],&cfg->wall_clips[6],
        &cfg->ko_clips[1],&cfg->ko_clips[2],&cfg->ko_clips[3],&cfg->ko_clips[4]};
    unsigned char b[12], row[W*4];
    unsigned px=0;
    if (sizeof(float)!=4 || !exact(f,b,10) || memcmp(b,"MOA1",4) ||
        u16(b+4)!=NPOSE || u16(b+6)!=W || u16(b+8)!=H) return NULL;
    Art *a=calloc(1,sizeof *a);
    if(!a) return NULL;
    for(unsigned y=0;y<H;++y) {
        if(!exact(f,row,sizeof row)) goto bad;
        for(unsigned x=0;x<W;++x) {
            if(row[x*4+3]!=255) goto bad;
            a->ground[y*W+x]=rgba(row+x*4);
        }
    }
    for(unsigned c=0;c<NPOSE;++c) {
        if(!exact(f,b,2)) goto bad;
        const unsigned count=u16(b);
        if (!count || count>OPENING_CLIP_LIMIT || count!=cc[c]->count) goto bad;
        a->clips[c].count=count;
        for(unsigned j=0;j<count;++j) {
            if(!exact(f,b,12)) goto bad;
            const unsigned w=u16(b),h=u16(b+2);
            const int x=s16(b+4),y=s16(b+6);
            if(!w||w>256||!h||h>256||x<-256||x>256||y<-256||y>256 ||
               f32(b+8)!=cc[c]->duration[j] || (px+=w*h)>2000000) goto bad;
            Sprite *s=&a->clips[c].frames[j];
            *s=(Sprite){w,h,x,y,malloc((size_t)w*h*4)};
            if (!s->rgba || !exact(f,s->rgba,(size_t)w*h*4)) goto bad;
        }
    }
    if(fgetc(f)!=EOF || ferror(f)) goto bad;
    return a;
bad:
    art_free(a);
    return NULL;
}

static uint32_t over(const unsigned char *s,uint32_t d)
{
    const unsigned a=s[3];
    if(a==255) return rgba(s);
    unsigned r=(s[0]*a+((d>>16)&255)*(255-a)+127)/255;
    unsigned g=(s[1]*a+((d>>8)&255)*(255-a)+127)/255;
    unsigned b=(s[2]*a+(d&255)*(255-a)+127)/255;
    return UINT32_C(0xff000000)|(uint32_t)r<<16|(uint32_t)g<<8|b;
}

static int draw(const Art *a, bool visible, bool bug, enum OpeningPose pose,
                unsigned frame, OpeningVec3 p, bool left, int camera_x, int camera_y)
{
    if (!visible) return 0;
    const unsigned i=bug ? (unsigned)pose+3 : (unsigned)pose;
    if (i>=NPOSE || (!bug && i>=3) || frame>=a->clips[i].count) return -1;
    const Sprite *s=&a->clips[i].frames[frame];
    const int x=(int)p.x-camera_x+(left ? -s->x-(int)s->w : s->x);
    const int y=(int)(p.y-p.z)-camera_y+s->y;
    unsigned n=0;
    for(unsigned j=0;j<s->h;++j) {
        const int ty=y+(int)j;
        if ((unsigned)ty>=H) continue;
        for(unsigned k=0;k<s->w;++k) {
            const int tx=x+(int)k;
            if ((unsigned)tx>=W) continue;
            const unsigned sx=left ? s->w-1-k : k;
            const unsigned char *q=s->rgba+4*(j*s->w+sx);
            if(q[3]) {
                uint32_t *d=&pixels[ty*W+tx], v=over(q,*d);
                n+=v!=*d;
                *d=v;
            }
        }
    }
    return (int)n;
}

static int actor(const Art *a, const OpeningWitness *w, const OpeningCameraRect *c,bool bug)
{
    if(!bug && w->hero_pose==OPENING_POSE_DOWN) return 0; /* No player-life presentation. */
    return draw(a,bug?w->bug_visible:w->hero_spawned,bug,bug?w->bug_pose:w->hero_pose,
        bug?w->bug_attack_frame:w->hero_attack_frame,bug?w->bug:w->hero,
        bug?w->bug_face_left:w->hero_face_left,c->left,c->top);
}

static uint64_t digest(const uint32_t *b)
{
    uint64_t h=UINT64_C(14695981039346656037);
    for(size_t i=0;i<(size_t)W*H;++i){ h^=b[i];h*=UINT64_C(1099511628211); }
    return h;
}

static int keyboard(SDL_Keycode key)
{
    switch(key) {
        case SDLK_LEFT:return LEFT; case SDLK_RIGHT:return RIGHT;
        case SDLK_UP:return UP; case SDLK_DOWN:return DOWN;
        case SDLK_x:return ATTACK; default:return -1;
    }
}

static int pad(unsigned key)
{
    switch(key) {
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:return LEFT;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:return RIGHT;
        case SDL_CONTROLLER_BUTTON_DPAD_UP:return UP;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:return DOWN;
        case SDL_CONTROLLER_BUTTON_X:return ATTACK;
        default:return -1;
    }
}

static void change(Keys *k, bool *bank, int i, bool down)
{
    if(i<0) return;
    bool already=k->k[ATTACK]||k->p[ATTACK];
    bank[i]=down;
    if(i==ATTACK&&down&&!already) k->tap=true;
}

/* One press is queued as a light tap; rubber-banding a held physical key into
 * a heavy strike is outside this runtime. Movement uses the real held state. */
static void poll(Keys *k,SDL_GameController **gp)
{
    SDL_Event e;
    while(SDL_PollEvent(&e)) {
        if(e.type==SDL_QUIT) k->stop=true;
        if(e.type==SDL_WINDOWEVENT&&e.window.event==SDL_WINDOWEVENT_FOCUS_LOST){
            memset(k->k,0,sizeof k->k);
            memset(k->p,0,sizeof k->p);
            k->tap=false;
        }
        if(e.type==SDL_KEYDOWN || e.type==SDL_KEYUP) {
            if(!e.key.repeat) change(k,k->k,keyboard(e.key.keysym.sym),e.type==SDL_KEYDOWN);
            if(e.key.keysym.sym==SDLK_ESCAPE) k->stop=true;
        } else if(e.type==SDL_CONTROLLERDEVICEADDED && !*gp && SDL_IsGameController(e.cdevice.which)) {
            *gp=SDL_GameControllerOpen(e.cdevice.which);
        } else if(e.type==SDL_CONTROLLERDEVICEREMOVED && *gp &&
                SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(*gp))==e.cdevice.which) {
            SDL_GameControllerClose(*gp);
            *gp=NULL;
            memset(k->p,0,sizeof k->p);
            k->tap=false;
        } else if((e.type==SDL_CONTROLLERBUTTONDOWN || e.type==SDL_CONTROLLERBUTTONUP) && *gp &&
                SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(*gp))==e.cbutton.which) {
            change(k,k->p,pad(e.cbutton.button),e.type==SDL_CONTROLLERBUTTONDOWN);
        }
    }
}

static bool scripted(bool prev[5], const OpeningWitness *w,bool entered,bool injured)
{
    static const SDL_Keycode code[5]={SDLK_LEFT,SDLK_RIGHT,SDLK_UP,SDLK_DOWN,SDLK_x};
    bool wanted[5]={0};
    if(entered&&injured&&w->player_has_control&&!w->hit_frozen&&w->bug_hp) {
        const float x=w->bug.x-w->hero.x,y=w->bug.y-w->hero.y;
        if(fabsf(y)>8) wanted[y>0 ? DOWN : UP]=true;
        else if(x>70) wanted[RIGHT]=true;
        else if(x<18) wanted[LEFT]=true;
        else wanted[ATTACK]=!prev[ATTACK];
    }
    for(unsigned i=0;i<5;++i) if(prev[i]!=wanted[i]) {
        SDL_Event ev={0};
        ev.type=wanted[i]?SDL_KEYDOWN:SDL_KEYUP;
        ev.key.state=wanted[i]?SDL_PRESSED:SDL_RELEASED;
        ev.key.keysym.sym=code[i];
        if(SDL_PushEvent(&ev)!=1) return false;
        prev[i]=wanted[i];
    }
    return true;
}

int main(int argc,char **argv)
{
    if(argc<2||argc>4) return fprintf(stderr,"Usage: opening-live ART [--auto] [--frames]\n"),2;
    bool automated=false,raw=false;
    for(int i=2;i<argc;++i) {
        if(!strcmp(argv[i],"--auto")) automated=true;
        else if(!strcmp(argv[i],"--frames")) raw=true;
        else return 2;
    }
    int rc=1;
    OpeningRuntimeConfig cfg=private_config;
    OpeningRuntime *s=NULL;
    Art *a=NULL;
    SDL_Window *win=NULL;
    SDL_Renderer *render=NULL;
    SDL_Texture *texture=NULL;
    SDL_GameController *gp=NULL;
    FILE *f=fopen(argv[1],"rb");
    if(!f) return perror("private MOA1"),1;
    a=load_art(f,&cfg);
    if(fclose(f) || !a || !opening_terrain_decode(&cfg.terrain,private_terrain,sizeof private_terrain) ||
        !(s=opening_runtime_create(&cfg))) {
        fprintf(stderr,"invalid private exact art or runtime configuration\n");
        goto done;
    }
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER|SDL_INIT_GAMECONTROLLER)) goto failed;
    win=SDL_CreateWindow("MCI native opening _020 (static Ground01 / light input test)",
         SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,W*2,H*2,0);
    if(!win) goto failed;
    render=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);
    if(!render) goto failed;
    texture=SDL_CreateTexture(render,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,W,H);
    if(!texture||SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_NONE)||
        SDL_RenderSetLogicalSize(render,W,H)) goto failed;
    /* Render exact native pixels into its own logical-size texture first so
     * display scaling cannot change readback or raw proof pixels. */
    SDL_Texture *target=SDL_CreateTexture(render,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_TARGET,W,H);
    if(!target||SDL_SetTextureBlendMode(target,SDL_BLENDMODE_NONE)) goto failed;
    const uint64_t base=SDL_GetPerformanceCounter(),hz=SDL_GetPerformanceFrequency();
    if(!hz) goto failed;
    OpeningWitness w={0}; Keys k={0};
    bool prev[5]={0},down_last=false,entered=false,injured=false,cleared=false;
    uint64_t deadline=0,roll=UINT64_C(14695981039346656037);
    unsigned ticks=0,distinct=0,hero_frames=0,bug_frames=0,hits=0,swing_edges=0;
    unsigned last_hp=cfg.authored.bug_max_hp, flags=0;
    const unsigned expected=OPENING_BLOCK_ACQUIRED|OPENING_CUTSCENE_CLEAR|OPENING_ISSUED_WALL_TRIGGER|
        OPENING_COMBAT_ENTERED|OPENING_GROUNDED_KO|OPENING_WAVE_CLEARED_BY_KO;
    fprintf(stderr,"SDL %s; arrows or D-pad, X taps; gameplay source is exact native runtime. Static Ground01, no retail intro presentation/audio/HUD; moving Idle only.\n",SDL_GetCurrentVideoDriver());
    for(;;) {
        uint64_t now=(SDL_GetPerformanceCounter()-base)*60;
        if(now<deadline){SDL_Delay(1);continue;}
        if(now-deadline>hz*4) deadline=now;
        deadline+=hz;
        if(automated&&!scripted(prev,&w,entered,injured)) goto failed;
        poll(&k,&gp);
        if(k.stop){rc=automated?1:0;break;}
        const bool tap=k.tap&&!down_last&&w.player_has_control;
        if(!down_last) k.tap=false;
        down_last=tap;
        OpeningInput in={(k.k[RIGHT]||k.p[RIGHT])-(k.k[LEFT]||k.p[LEFT]),
            (k.k[DOWN]||k.p[DOWN])-(k.k[UP]||k.p[UP]),tap,tap};
        swing_edges+=tap;
        if(!cleared && !opening_runtime_tick(s,in,true,&w)) {
            fprintf(stderr,"native tick %u: %s\n",ticks,opening_runtime_error(s));
            goto done;
        }
        memcpy(pixels,a->ground,sizeof pixels);
        bool bug_back=w.bug.y<=w.hero.y;
        int first=actor(a,&w,&cfg.combat_camera,bug_back);
        int second=actor(a,&w,&cfg.combat_camera,!bug_back);
        if(first<0||second<0){fprintf(stderr,"unmapped native pose at tick %u\n",w.tick);goto done;}
        hero_frames+=(bug_back?second:first)>0;
        bug_frames+=(bug_back?first:second)>0;
        if(SDL_UpdateTexture(texture,NULL,pixels,W*4)||SDL_SetRenderTarget(render,target)||
           SDL_RenderCopy(render,texture,NULL,NULL)||
           SDL_RenderReadPixels(render,NULL,SDL_PIXELFORMAT_ARGB8888,readback,W*4)||
           SDL_SetRenderTarget(render,NULL)||SDL_RenderClear(render)||
           SDL_RenderCopy(render,target,NULL,NULL)) goto failed;
        if(memcmp(pixels,readback,sizeof pixels)){fprintf(stderr,"SDL readback mismatch\n");goto done;}
        SDL_RenderPresent(render);
        if(raw&&fwrite(readback,sizeof readback,1,stdout)!=1){perror("raw frame");goto done;}
        if(!cleared) {
            flags|=w.transitions;
            entered|=(w.transitions&OPENING_COMBAT_ENTERED)!=0;
            injured|=w.player_hit;
            if(w.bug_hit) {
                if(last_hp<w.bug_hp || last_hp-w.bug_hp!=cfg.authored.light_damage) goto done;
                ++hits;
            }
            if(w.transitions||w.bug_hit||w.player_hit)
                fprintf(stderr,"native tick=%u row=%d transitions=%u hp=%u/%u poses=%d/%d camera=%d blockers=%u\n",
                        w.tick,w.row,w.transitions,w.player_hp,w.bug_hp,w.hero_pose,w.bug_pose,w.camera_block_owned,w.blocker_count);
            last_hp=w.bug_hp;
        }
        if(automated) {
            if(ticks>=MAX_TICKS){fprintf(stderr,"auto tick limit\n");goto done;}
            uint64_t sig=digest(readback);
            bool fresh=true;
            for(unsigned i=0;i<ticks;++i) if(seen[i]==sig){fresh=false;break;}
            seen[ticks]=sig;
            distinct+=fresh;
            roll^=sig;roll*=UINT64_C(1099511628211);
        }
        ++ticks;
        if(w.transitions&OPENING_WAVE_CLEARED_BY_KO) {
            cleared=true;
            if(!automated) continue;
            if(!entered||!injured||flags!=expected||!w.bug_ko||w.bug_hp||!w.player_hp||
               w.row!=OPENING_ROW_TROUBLE||w.blocker_count||!w.camera_block_owned||
               w.camera_released||hits!=5||!hero_frames||!bug_frames||distinct<10) {
                fprintf(stderr,"incomplete SDL/native witness: flags=%u/%u hits=%u pixels=%u/%u distinct=%u\n",flags,expected,hits,hero_frames,bug_frames,distinct);
                goto done;
            }
            fprintf(stderr,"PASS: %u live SDL frames, %u unique, hero=%u bug=%u visible, %u tap edges, %u hits, rolling %016" PRIx64 ", elapsed %.3fs\n",
                ticks,distinct,hero_frames,bug_frames,swing_edges,hits,roll,(double)(SDL_GetPerformanceCounter()-base)/(double)hz);
            rc=0;
            break;
        }
        if(!automated&&!w.player_hp) cleared=true;
    }
    if(raw&&fflush(stdout)) rc=1;
    goto done;
failed:
    fprintf(stderr,"SDL: %s\n",SDL_GetError());
done:
    if(gp) SDL_GameControllerClose(gp);
    if(texture) SDL_DestroyTexture(texture);
    if(render) SDL_DestroyRenderer(render); /* includes target */
    if(win) SDL_DestroyWindow(win);
    SDL_Quit();
    opening_runtime_destroy(s);
    art_free(a);
    return rc;
}
