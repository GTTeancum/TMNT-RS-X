/* Runs the composed controller -> scene -> collision -> KO -> wave path.
 * The source-only script supplies the owner's transient cfg and terrain. */
#include "opening_runtime.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "opening_private_config.inc"

static int run(bool inactive,bool wrong_camera)
{
    OpeningRuntimeConfig cfg=private_config;
    if (!opening_terrain_decode(&cfg.terrain,private_terrain,sizeof private_terrain))
        return fprintf(stderr,"invalid authored local terrain\n"),1;
    OpeningRuntime *s=opening_runtime_create(&cfg);
    if (!s)
        return fprintf(stderr,"couldn't initialize private Story config\n"),1;
    OpeningWitness w={0};
    if (wrong_camera) opening_runtime_allow_camera(s,false);
    bool entered=false, injured=false, attack_sent=false, lethal_still_blocked=false;
    unsigned events=0,hits=0,block_start=0;
    unsigned last_hero=cfg.authored.player_max_hp,last_bug=cfg.authored.bug_max_hp;
    int result=1;
    for (unsigned tick=0;tick<2500;++tick) {
        OpeningInput input={0};
        if (!wrong_camera && !inactive && entered && injured && w.player_has_control && !w.hit_frozen && w.bug_hp>0) {
            float x=w.bug.x-w.hero.x,y=w.bug.y-w.hero.y;
            if (fabsf(y)>8)
                input.vertical=y>0 ? 1 : -1;
            else if (x>70)
                input.horizontal=1;
            else if (x<18)
                input.horizontal=-1;
            else if (!attack_sent)
                input.attack_held=input.attack_pressed=true;
        }
        attack_sent=input.attack_pressed;
        if (!opening_runtime_tick(s,input,true,&w)) {
            fprintf(stderr,"native tick %u failed: %s (hero %.2f, %.2f; Bug %.2f, %.2f)\n",
                    tick,opening_runtime_error(s),w.hero.x,w.hero.y,w.bug.x,w.bug.y);
            goto done;
        }
        events|=w.transitions;
        if (w.transitions&OPENING_BLOCK_ACQUIRED) block_start=w.tick;
        if ((w.transitions&OPENING_CUTSCENE_CLEAR) &&
            (!block_start || (w.tick-block_start)/60.0f+1e-5f<cfg.intro_row_delay)) {
            fprintf(stderr,"intro row skipped authored delay\n");goto done;
        }
        if (w.transitions&OPENING_ISSUED_WALL_TRIGGER) {
            const float initial_z=cfg.wall.jump_speed*sinf(cfg.wall.elevation_degrees*0.0174532925199433f);
            const float speed=fmaxf(cfg.wall.gravity_max_speed,initial_z-fabsf(cfg.wall.gravity_z)/60);
            if (fabsf(w.bug.z-(cfg.wall.origin.z+speed/60))>.003f) {
                fprintf(stderr,"wall launch did not follow the owned base displacement step\n");goto done;
            }
        }
        if (w.transitions&OPENING_COMBAT_ENTERED) entered=true;
        if (w.player_hit) {
            if (last_hero<10 || w.player_hp!=last_hero-10) {
                fprintf(stderr,"unexpected reciprocal hit damage\n");
                goto done;
            }
            injured=true;
        } else if (w.player_hp!=last_hero) {
            fprintf(stderr,"player HP changed without a hit witness\n");
            goto done;
        }
        if (w.bug_hit) {
            if (!w.bug_hp) lethal_still_blocked=w.bug_is_blocking && !w.ko_grounded;
            if (w.bug_hp!=last_bug-20) {
                fprintf(stderr,"unexpected accepted neutral damage\n");
                goto done;
            }
            ++hits;
        } else if (w.bug_hp!=last_bug) {
            fprintf(stderr,"Bug HP changed without a hit witness\n");
            goto done;
        }
        if (w.transitions || last_hero!=w.player_hp || last_bug!=w.bug_hp)
            printf("tick=%u row=%d events=%u hp=%u/%u pos=(%.2f,%.2f)/(%.2f,%.2f,%.2f) blockers=%u\n",
                   w.tick,w.row,w.transitions,w.player_hp,w.bug_hp,
                   w.hero.x,w.hero.y,w.bug.x,w.bug.y,w.bug.z,w.blocker_count);
        last_hero=w.player_hp;last_bug=w.bug_hp;
        if (wrong_camera && tick==360) {
            if (w.row!=OPENING_ROW_NONE || w.camera_block_owned || events!=0)
                goto done;
            puts("PASS: wrong camera cannot issue the opening wall trigger.");
            result=0;
            goto done;
        }
        if (inactive && entered && injured && tick>300) {
            if (w.row!=OPENING_ROW_WALL_BUG || !w.bug_is_blocking ||
                w.bug_hp!=cfg.authored.bug_max_hp || w.camera_released)
                goto done;
            puts("PASS: no attacks from player; wall row retained with live blocker and no timer.");
            result=0;
            goto done;
        }
        if (w.transitions&OPENING_WAVE_CLEARED_BY_KO) {
            const unsigned expected=OPENING_BLOCK_ACQUIRED|OPENING_CUTSCENE_CLEAR|
                OPENING_ISSUED_WALL_TRIGGER|OPENING_COMBAT_ENTERED|OPENING_GROUNDED_KO|OPENING_WAVE_CLEARED_BY_KO;
            if (!inactive && injured && entered && events==expected && w.player_hp>0 &&
                w.bug_ko && w.ko_grounded && w.ko_bounced && lethal_still_blocked &&
                w.bug_visible && w.bug_pose==OPENING_POSE_DOWN &&
                !w.bug_is_blocking && w.bug_hp==0 && hits==5 &&
                w.row==OPENING_ROW_TROUBLE && w.camera_block_owned && !w.camera_released) {
                puts("PASS: intro, wall jump, reciprocal fight, true KO and next wave in one native loop.");
                result=0;
            }
            goto done;
        }
    }
    fprintf(stderr,"trace incomplete: row %d hp %u/%u hits=%u, hero %.2f %.2f, Bug %.2f %.2f\n",
            w.row,w.player_hp,w.bug_hp,hits,w.hero.x,w.hero.y,w.bug.x,w.bug.y);
done:
    opening_runtime_destroy(s);
    return result;
}

int main(int argc,char **argv)
{
    if (argc==1) return run(false,false);
    if (argc==2 && !strcmp(argv[1],"--no-input")) return run(true,false);
    if (argc==2 && !strcmp(argv[1],"--wrong-camera")) return run(false,true);
    return 2;
}
