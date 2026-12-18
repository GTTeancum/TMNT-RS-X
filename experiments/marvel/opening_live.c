#define _POSIX_C_SOURCE 200809L
/* Host-only live presentation of the true _020 native opening runtime.
 * Simulation and asset pixels stay separate. Not the original cutscene/HUD. */
#include "opening_runtime.h"
#ifndef OPENING_CONFIG_FROM_PIPE
#include "opening_private_config.inc"
#endif

#include <SDL.h>
#include <inttypes.h>
#include <fcntl.h>
#include <unistd.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef OPENING_PAINT_FROM_PIPE
#include "opening_paint.h"
#include "opening_terrain_io.h"
#include "opening_tape.h"
#endif

enum { W=OPENING_PAINT_W,H=OPENING_PAINT_H,MAX_TICKS=4500 };
typedef struct Keys { bool k[5],p[5], tap, stop; } Keys;
enum { LEFT, RIGHT, UP, DOWN, ATTACK };
static uint32_t pixels[W*H],readback[W*H];
static uint8_t owners[W*H];
static uint64_t seen[MAX_TICKS];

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
static void poll(Keys *k,SDL_GameController **gp,bool injected_only)
{
    SDL_Event e;
    while(SDL_PollEvent(&e)) {
        if(e.type==SDL_QUIT) k->stop=true;
        if(injected_only&&e.type!=SDL_KEYDOWN&&e.type!=SDL_KEYUP) continue;
        if(e.type==SDL_WINDOWEVENT&&e.window.event==SDL_WINDOWEVENT_FOCUS_LOST){
            memset(k->k,0,sizeof k->k);
            memset(k->p,0,sizeof k->p);
            k->tap=false;
        }
        if(e.type==SDL_KEYDOWN || e.type==SDL_KEYUP) {
            if(injected_only&&e.key.windowID!=0) continue;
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

static bool issue_keys(bool prev[5],const bool wanted[5])
{
    static const SDL_Keycode code[5]={SDLK_LEFT,SDLK_RIGHT,SDLK_UP,SDLK_DOWN,SDLK_x};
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


static bool scripted(bool prev[5], const OpeningWitness *w,bool entered,bool injured,
                     bool continue_left,bool guard_received,bool full)
{
    bool wanted[5]={0};
    if(full) {
        if(w->player_has_control&&!w->hit_frozen&&w->row!=OPENING_ROW_FIRST_DROP) {
            const OpeningFoeWitness *target=NULL;
            float best=1e9f;
            for(unsigned i=0;i<OPENING_FOE_LIMIT;++i) {
                const OpeningFoeWitness *b=&w->foes[i];
                if(!b->active||!b->entered||!b->hp) continue;
                const float dx=b->position.x-w->hero.x,dy=b->position.y-w->hero.y;
                const float d=dx*dx+dy*dy;
                if(d<best){best=d;target=b;}
            }
            if(target) {
                const float dx=target->position.x-w->hero.x,dy=target->position.y-w->hero.y;
                if(fabsf(dy)>8) wanted[dy>0?DOWN:UP]=true;
                else if(fabsf(dx)>68||(dx<0)!=w->hero_face_left) wanted[dx<0?LEFT:RIGHT]=true;
                else wanted[ATTACK]=!prev[ATTACK];
            }
        }
    } else if(continue_left) wanted[LEFT]=true;
    else if(!guard_received&&entered&&injured&&w->player_has_control&&!w->hit_frozen&&w->bug_hp) {
        const float x=w->bug.x-w->hero.x,y=w->bug.y-w->hero.y;
        if(fabsf(y)>8) wanted[y>0 ? DOWN : UP]=true;
        else if(x>70) wanted[RIGHT]=true;
        else if(x<18) wanted[LEFT]=true;
        else wanted[ATTACK]=!prev[ATTACK];
    }
    return issue_keys(prev,wanted);
}

static bool tape_keys(bool prev[5],uint8_t bits)
{
    OpeningInput in;
    if(!opening_tape_input(bits,&in)) return false;
    const bool wanted[5]={in.horizontal<0,in.horizontal>0,in.vertical<0,in.vertical>0,in.attack_pressed};
    return issue_keys(prev,wanted);
}

static bool save_private_tape(const char *path,const OpeningTape *t)
{
    int fd=open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
    if(fd<0) return false;
    FILE *f=fdopen(fd,"wb");
    if(!f) {close(fd);(void)remove(path);return false;}
    bool ok=opening_tape_write(f,t);
    if(fclose(f)) ok=false;
    if(!ok) (void)remove(path);
    return ok;
}

int main(int argc,char **argv)
{
    if(argc<3) return fprintf(stderr,"Usage: opening-live ART TERRAIN [--auto] [--frames] [--continuation|--guard-demo|--full-block] [--record-tape PATH|--replay-tape PATH|--pipe-tape]\n"),2;
    bool automated=false,raw=false,continuation=false,guard=false,full=false,pipe_tape=false;
    const char *record_path=NULL,*replay_path=NULL;
    for(int i=3;i<argc;++i) {
        if(!strcmp(argv[i],"--auto")) automated=true;
        else if(!strcmp(argv[i],"--frames")) raw=true;
        else if(!strcmp(argv[i],"--continuation")) continuation=true;
        else if(!strcmp(argv[i],"--guard-demo")) guard=true;
        else if(!strcmp(argv[i],"--full-block")) full=true;
        else if(!strcmp(argv[i],"--pipe-tape")) pipe_tape=true;
        else if(!strcmp(argv[i],"--record-tape")&&i+1<argc&&!record_path) record_path=argv[++i];
        else if(!strcmp(argv[i],"--replay-tape")&&i+1<argc&&!replay_path) replay_path=argv[++i];
        else return 2;
    }
    bool recording=record_path||pipe_tape;
    if((int)!!record_path+(int)!!replay_path+(int)pipe_tape>1 ||
        ((recording||replay_path)&&(!full||raw||sizeof(float)!=4)))
        return fprintf(stderr,"choose exactly one full-block tape operation, without --frames\n"),2;
    if(recording||replay_path) automated=true;
    int rc=1;
    OpeningRuntimeConfig cfg=private_config;
    OpeningTerrainStorage terrain_storage;
    if(!opening_terrain_load(argv[2],opening_terrain_cols,&terrain_storage,&cfg.terrain))
        return fprintf(stderr,"missing, invalid or wrong-width private terrain sidecar\n"),1;
    if((continuation||full)!=cfg.continue_after_wall||full!=cfg.continue_until_unlock||
        guard!=cfg.enable_reactive_guard||((int)continuation+(int)full+(int)guard)>1)
        return fprintf(stderr,"requested render mode differs from private build configuration\n"),2;
    OpeningRuntime *s=NULL;
    OpeningTape *tape=NULL;
    Art *a=NULL;
    SDL_Window *win=NULL;
    SDL_Texture *target=NULL;
    SDL_Renderer *render=NULL;
    SDL_Texture *texture=NULL;
    SDL_GameController *gp=NULL;
    FILE *f=fopen(argv[1],"rb");
    if(!f) return perror("private MOA1"),1;
    a=load_art(f,&cfg);
    if(fclose(f) || !a ||
        !(s=opening_runtime_create(&cfg))) {
        fprintf(stderr,"invalid private exact art or runtime configuration\n");
        goto done;
    }
    if(recording||replay_path) {
        tape=calloc(1,sizeof *tape);
        if(!tape) goto done;
    }
    if(replay_path) {
        FILE *tf=fopen(replay_path,"rb");
        if(!tf) {perror("private MOT1");goto done;}
        bool ok=opening_tape_read(tf,tape);
        if(fclose(tf)||!ok){fprintf(stderr,"invalid private MOT1 input tape\n");goto done;}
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
    target=SDL_CreateTexture(render,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_TARGET,W,H);
    if(!target||SDL_SetTextureBlendMode(target,SDL_BLENDMODE_NONE)) goto failed;
    const uint64_t base=SDL_GetPerformanceCounter(),hz=SDL_GetPerformanceFrequency();
    if(!hz) goto failed;
    OpeningWitness w={0}; Keys k={0};
    bool prev[5]={0},down_last=false,entered=false,injured=false,finished=false,first_clear=false;
    unsigned first_drop=0,voice1=0,second_drop=0,later_attacks=0,left_ticks=0,guard_tick=0,both=0;
    float hero_at_drop=0;
    bool first_landed=false,second_landed=false;
    unsigned visible[OPENING_FOE_LIMIT+2]={0},snapshot_visible=0;
    unsigned accepted=0,done_tick=0;
    if(automated&&continuation) opening_runtime_audio_ready(s,false);
    uint64_t deadline=0,roll=UINT64_C(14695981039346656037);
    unsigned ticks=0,distinct=0,hits=0,swing_edges=0;
    uint64_t first_hash=0;
    unsigned last_hp=cfg.authored.bug_max_hp, flags=0;
    const unsigned expected=OPENING_BLOCK_ACQUIRED|OPENING_CUTSCENE_CLEAR|OPENING_ISSUED_WALL_TRIGGER|
        OPENING_COMBAT_ENTERED|OPENING_GROUNDED_KO|OPENING_WAVE_CLEARED_BY_KO;
    fprintf(stderr,"SDL %s; arrows or D-pad, X taps; gameplay source is exact native runtime. Static Ground01, no retail intro presentation/audio/HUD; moving Idle only.\n",SDL_GetCurrentVideoDriver());
    for(;;) {
        uint64_t now=(SDL_GetPerformanceCounter()-base)*60;
        if(now<deadline){SDL_Delay(1);continue;}
        if(now-deadline>hz*4) deadline=now;
        deadline+=hz;
        if(replay_path) {
            if(ticks>=tape->count) {fprintf(stderr,"tape exhausted before camera release\n");goto done;}
            if(!tape_keys(prev,tape->frame[ticks].buttons)) goto failed;
        } else if(automated) {
            bool left=continuation&&first_clear&&voice1&&w.row==OPENING_ROW_FIRST_DROP&&
                w.player_has_control&&left_ticks<8;
            if(left) ++left_ticks;
            if(!scripted(prev,&w,entered,injured,left,guard_tick!=0,full)) goto failed;
        }
        poll(&k,&gp,automated);
        if(k.stop){rc=automated?1:0;break;}
        const bool tap=k.tap&&!down_last&&w.player_has_control;
        if(!down_last) k.tap=false;
        down_last=tap;
        OpeningInput in={(k.k[RIGHT]||k.p[RIGHT])-(k.k[LEFT]||k.p[LEFT]),
            (k.k[DOWN]||k.p[DOWN])-(k.k[UP]||k.p[UP]),tap,tap};
        swing_edges+=tap;
        uint8_t tape_bits=0;
        if(tape&&!opening_tape_bits(in,&tape_bits)) goto done;
        if(replay_path&&tape->frame[ticks].buttons!=tape_bits) {
            fprintf(stderr,"SDL input diverged at tape tick %u\n",ticks+1);goto done;
        }
        if(!finished && !opening_runtime_tick(s,in,true,&w)) {
            fprintf(stderr,"native tick %u: %s\n",ticks,opening_runtime_error(s));
            OpeningVec3 contact;unsigned id;
            if(opening_runtime_failed_contact(s,&contact,&id))
                fprintf(stderr,"unsupported actor %u at (%.3f,%.3f,%.3f)\n",id,
                        (double)contact.x,(double)contact.y,(double)contact.z);
            goto done;
        }
        if(!opening_paint_snapshot(pixels,automated?owners:NULL,a,&w,&cfg.combat_camera)) {
            fprintf(stderr,"unmapped native actor or pose at tick %u\n",w.tick);
            goto done;
        }
        unsigned count[OPENING_FOE_LIMIT+2]={0};
        if(automated) {
            for(unsigned pos=0;pos<W*H;++pos)
                if(owners[pos]) ++count[owners[pos]];
            for(unsigned id=1;id<OPENING_FOE_LIMIT+2;++id) visible[id]+=count[id]!=0;
            if(count[3]&&count[4]) ++both;
        }
        if(SDL_UpdateTexture(texture,NULL,pixels,W*4)||SDL_SetRenderTarget(render,target)||
           SDL_RenderCopy(render,texture,NULL,NULL)||
           SDL_RenderReadPixels(render,NULL,SDL_PIXELFORMAT_ARGB8888,readback,W*4)||
           SDL_SetRenderTarget(render,NULL)||SDL_RenderClear(render)||
           SDL_RenderCopy(render,target,NULL,NULL)) goto failed;
        if(memcmp(pixels,readback,sizeof pixels)){fprintf(stderr,"SDL readback mismatch\n");goto done;}
        SDL_RenderPresent(render);
        if(raw&&fwrite(readback,sizeof readback,1,stdout)!=1){perror("raw frame");goto done;}
        if(!finished) {
            flags|=w.transitions;
            accepted|=w.accepted_hit_mask;
            for(unsigned i=0;i<OPENING_FOE_LIMIT;++i) if(w.foes[i].visible) snapshot_visible|=1u<<i;
            entered|=(w.transitions&OPENING_COMBAT_ENTERED)!=0;
            injured|=w.player_hit;
            if(w.bug_hit&&(w.accepted_hit_mask&1u)) {
                if(last_hp<w.bug_hp || last_hp-w.bug_hp!=cfg.authored.light_damage) goto done;
                ++hits;
            }
            if(w.transitions||w.bug_hit||w.player_hit||(full&&w.accepted_hit_mask))
                fprintf(stderr,"native tick=%u row=%d transitions=%u hp=%u/%u poses=%d/%d camera=%d blockers=%u masks=%x/%x\n",
                        w.tick,w.row,w.transitions,w.player_hp,w.bug_hp,w.hero_pose,w.bug_pose,w.camera_block_owned,w.blocker_count,w.accepted_hit_mask,w.incoming_hit_mask);
            last_hp=w.bug_hp;
            if(first_clear) later_attacks|=w.incoming_hit_mask;
            if(w.guarded_hit_mask) {
                if(!guard||guard_tick||w.guarded_hit_mask!=1||w.bug_hp!=cfg.authored.bug_max_hp||
                   w.foes[0].pose!=OPENING_POSE_BLOCK||w.bug_hit||!w.foes[0].blocks||
                   (automated&&!count[2])) goto done;
                guard_tick=w.tick;
            }
        }
        if(automated) {
            if(ticks>=MAX_TICKS){fprintf(stderr,"auto tick limit\n");goto done;}
            uint64_t sig=digest(readback);
            if(tape) {
                uint64_t witness=opening_tape_witness(&w);
                if(recording) tape->frame[tape->count++]=(OpeningTapeFrame){witness,sig,tape_bits};
                else if(tape->frame[ticks].witness!=witness||tape->frame[ticks].pixels!=sig) {
                    fprintf(stderr,"MOT1 mismatch at tick %u (witness=%d pixels=%d)\n",ticks+1,
                        tape->frame[ticks].witness!=witness,tape->frame[ticks].pixels!=sig);
                    goto done;
                }
            }
            bool fresh=true;
            for(unsigned i=0;i<ticks;++i) if(seen[i]==sig){fresh=false;break;}
            seen[ticks]=sig;
            distinct+=fresh;
            roll^=sig;roll*=UINT64_C(1099511628211);
        }
        ++ticks;
        if(!finished && (w.transitions&OPENING_WAVE_CLEARED_BY_KO)) {
            first_clear=true;
            if(automated && !full && (!entered||!injured||flags!=expected||!w.bug_ko||!w.ko_grounded||!w.ko_bounced||
               w.bug_hp||!w.player_hp||w.row!=OPENING_ROW_TROUBLE||w.blocker_count||!w.camera_block_owned||
               w.camera_released||hits!=5||!visible[1]||!visible[2]||distinct<10)) {
                fprintf(stderr,"incomplete first SDL fight\n");
                goto done;
            }
            first_hash=roll;
            if(!continuation&&!full) finished=true;
        }
        if(!finished && continuation && first_clear) {
            if(w.transitions&OPENING_ISSUED_FIRST_DROP) {
                if(w.row!=OPENING_ROW_FIRST_DROP||!w.foes[1].active||!w.foes[1].blocks||
                   w.foes[2].active||w.foes[0].blocks) goto done;
                first_drop=w.tick;
                hero_at_drop=w.hero.x;
            }
            if(automated&&first_drop&&w.tick==first_drop+20) opening_runtime_audio_ready(s,true);
            if(w.transitions&OPENING_PASSIVE_VO1) voice1=w.tick;
            if(w.transitions&OPENING_FIRST_DROP_ENTERED) first_landed=w.foes[1].entered&&w.foes[1].grounded;
            if(w.transitions&OPENING_ISSUED_SECOND_DROP) {
                if(w.row!=OPENING_ROW_SECOND_DROP||!w.foes[2].active||!w.foes[2].blocks) goto done;
                if(automated&&(!(w.transitions&OPENING_ADVANCED_ON_TIMEOUT)||!first_landed||!voice1||
                    w.passive_done||w.blocker_count!=2||!w.foes[1].blocks||
                    w.foes[1].identity==w.foes[2].identity||w.tick-first_drop<149)) goto done;
                second_drop=w.tick;
            }
            if(w.transitions&OPENING_SECOND_DROP_ENTERED) second_landed=w.foes[2].entered&&w.foes[2].grounded;
            if(automated&&second_landed&&w.passive_done&&second_drop&&both&&
               (later_attacks&6u)==6u&&w.foes[1].active&&w.foes[2].active&&
               w.foes[1].hp==cfg.drop_hp[0]&&w.foes[2].hp==cfg.drop_hp[1]&&
               w.blocker_count==2&&w.camera_block_owned) {
                if(left_ticks!=8||fabsf(w.hero.x-hero_at_drop)<1||!w.player_hp) goto done;
                finished=true;
            }
        }
        if(!finished&&full) {
            if(w.foes[3].entered&&w.foes[3].spawn_landings!=2) goto done;
            if(w.transitions&OPENING_BLOCK_DONE) {
                if(w.row!=OPENING_ROW_DONE||w.blocker_count||!w.camera_block_owned||w.camera_released) goto done;
                done_tick=w.tick;
            }
            if(w.camera_released) {
                const unsigned late=OPENING_ISSUED_BOUNCE|OPENING_ISSUED_FIRST_HOP|OPENING_ISSUED_FINAL_HOP;
                const unsigned all=(1u<<OPENING_FOE_LIMIT)-1u;
                if(!done_tick||w.tick<=done_tick||w.row!=OPENING_ROW_DONE||w.blocker_count||
                   w.camera_block_owned||!w.player_hp||(flags&late)!=late||
                   w.foes[3].spawn_landings!=2||w.foes[4].spawn_landings!=1||w.foes[5].spawn_landings!=1)
                    goto done;
                if(automated&&(accepted!=all||snapshot_visible!=all||!visible[5]||!visible[6]||!visible[7]))
                    goto done;
                fprintf(stderr,"full block: six foe masks hit=%x visible=%x; late final pixels=%u/%u/%u; Done=%u, release=%u\n",
                    accepted,snapshot_visible,visible[5],visible[6],visible[7],done_tick,w.tick);
                finished=true;
            } else if(!w.player_hp&&automated) {
                fprintf(stderr,"player defeated before camera release\n");goto done;
            }
        }
        if(automated&&guard&&guard_tick&&w.tick-guard_tick>=12) {
            if(w.foes[0].pose!=OPENING_POSE_BLOCK||!w.foes[0].blocks||!count[2]||hits||
               w.bug_hp!=cfg.authored.bug_max_hp||w.row!=OPENING_ROW_WALL_BUG) goto done;
            finished=true;
        }
        if(finished&&automated) {
            fprintf(stderr,"PASS: %u live SDL frames, %u unique, visible hero/wall/drop1/drop2=%u/%u/%u/%u, both drops=%u, %u X edges, %u first-fight hits, later attacker mask=%x, first hash=%016" PRIx64 ", final hash=%016" PRIx64 ", elapsed %.3fs\n",
                ticks,distinct,visible[1],visible[2],visible[3],visible[4],both,swing_edges,hits,later_attacks,
                first_hash,roll,(double)(SDL_GetPerformanceCounter()-base)/(double)hz);
            if(replay_path&&ticks!=tape->count) {
                fprintf(stderr,"camera released before end of tape\n");goto done;
            }
            if(record_path&&!save_private_tape(record_path,tape)) {perror("write private MOT1");goto done;}
            if(pipe_tape&&!opening_tape_write(stdout,tape)) {perror("write MOT1 stream");goto done;}
            if(tape) fprintf(stderr,"MOT1 %s: %u exact controller samples and %u pairs of witness/frame hashes\n",
                recording?"recorded":"open-loop replay matched",ticks,ticks);
            rc=0;
            break;
        }
        if(!automated&&!w.player_hp) finished=true;
    }
    if(raw&&fflush(stdout)) rc=1;
    goto done;
failed:
    fprintf(stderr,"SDL: %s\n",SDL_GetError());
done:
    if(gp) SDL_GameControllerClose(gp);
    if(target) SDL_DestroyTexture(target);
    if(texture) SDL_DestroyTexture(texture);
    if(render) SDL_DestroyRenderer(render);
    if(win) SDL_DestroyWindow(win);
    SDL_Quit();
    opening_runtime_destroy(s);
    art_free(a);
    free(tape);
    return rc;
}
