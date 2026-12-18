/* Runs the composed controller -> scene -> collision -> KO -> wave path.
 * The source-only script supplies the owner's transient cfg and terrain. */
#include "opening_runtime.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "opening_private_config.inc"

static int run(bool inactive,bool wrong_camera,bool continuation,bool dual,bool guard_demo)
{
    OpeningRuntimeConfig cfg=private_config;
    if (!opening_terrain_decode(&cfg.terrain,private_terrain,sizeof private_terrain))
        return fprintf(stderr,"invalid authored local terrain\n"),1;
    OpeningRuntime *s=opening_runtime_create(&cfg);
    if (!s)
        return fprintf(stderr,"couldn't initialize private Story config\n"),1;
    OpeningWitness w={0};
    if (wrong_camera) opening_runtime_allow_camera(s,false);
    if (continuation) opening_runtime_audio_ready(s,false);
    bool entered=false, injured=false, attack_sent=false, lethal_still_blocked=false;
    unsigned events=0,hits=0,block_start=0;
    unsigned first_drop_tick=0,second_drop_tick=0,voice1_tick=0;
    bool first_clear=false,first_drop_entered=false,second_drop_entered=false,moved_during_vo=false;
    unsigned later_attackers=0,motion_requests=0, guarded_tick=0;
    float row4_x=0;
    unsigned last_hero=cfg.authored.player_max_hp,last_bug=cfg.authored.bug_max_hp;
    int result=1;
    for (unsigned tick=0;tick<2500;++tick) {
        OpeningInput input={0};
        if (!guarded_tick && !wrong_camera && !inactive && entered && injured && w.player_has_control && !w.hit_frozen && w.bug_hp>0) {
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
        if (dual && first_clear && voice1_tick && w.row==OPENING_ROW_FIRST_DROP &&
            w.player_has_control && motion_requests<8) {
            input.horizontal=-1;
            ++motion_requests;
        }
        const float prev_x=w.hero.x;
        const bool motion_during_vo=input.horizontal && w.passive_started && !w.passive_done;
        attack_sent=input.attack_pressed;
        if (!opening_runtime_tick(s,input,true,&w)) {
            fprintf(stderr,"native tick %u failed: %s (hero %.2f, %.2f; Bug %.2f, %.2f)\n",
                    tick,opening_runtime_error(s),w.hero.x,w.hero.y,w.bug.x,w.bug.y);
            goto done;
        }
        events|=w.transitions;
        if (motion_during_vo && !w.player_hit && w.hero.x<prev_x) moved_during_vo=true;
        if (w.guarded_hit_mask) {
            if (!guard_demo || guarded_tick || w.guarded_hit_mask!=1 || w.bug_hp!=100 ||
                w.bug_pose!=OPENING_POSE_BLOCK || w.bug_hit || !w.bug_is_blocking) {
                fprintf(stderr,"invalid shield hit witness\n");goto done;
            }
            guarded_tick=w.tick;
            printf("tick=%u confirmed shield receipt, HP unchanged, Block pose still active\n",w.tick);
        }
        if (guarded_tick && w.tick-guarded_tick>=12) {
            if (w.bug_hp!=100 || w.bug_pose!=OPENING_POSE_BLOCK || w.bug_hit ||
                !w.bug_is_blocking || w.row!=OPENING_ROW_WALL_BUG)
                goto done;
            puts("PASS: authored reactive block consumed one strike, took no HP, and outlasted the .1s Block visual.");
            result=0;
            goto done;
        }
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
            if (first_clear) later_attackers|=w.incoming_hit_mask;
            unsigned delta=last_hero-w.player_hp;
            if (last_hero<w.player_hp || delta==0 ||
                ((!continuation || !first_clear)?delta!=10:delta%10!=0)) {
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
                if (!continuation) { result=0;goto done; }
                first_clear=true;
            } else {
                goto done;
            }
        }
        if (continuation && first_clear) {
            if (w.transitions&OPENING_ISSUED_FIRST_DROP) {
                if (w.row!=OPENING_ROW_FIRST_DROP || w.passive_started || !w.player_has_control ||
                    !w.foes[1].active || !w.foes[1].blocks || w.foes[2].active ||
                    w.foes[0].blocks || !w.camera_block_owned)
                    goto done;
                first_drop_tick=w.tick;
                row4_x=w.hero.x;
            }
            if (first_drop_tick && w.tick==first_drop_tick+20)
                opening_runtime_audio_ready(s,true);
            if (w.transitions&OPENING_PASSIVE_VO1) {
                if (!first_drop_tick || w.row!=OPENING_ROW_FIRST_DROP || !w.foes[1].active)
                    goto done;
                voice1_tick=w.tick;
            }
            if (w.transitions&OPENING_FIRST_DROP_ENTERED)
                first_drop_entered=w.foes[1].entered && w.foes[1].grounded;
            if (w.transitions&OPENING_ISSUED_SECOND_DROP) {
                if (!(w.transitions&OPENING_ADVANCED_ON_TIMEOUT) ||
                    !first_drop_entered || !voice1_tick || w.passive_done ||
                    w.row!=OPENING_ROW_SECOND_DROP || w.blocker_count!=2 ||
                    !w.foes[1].blocks || !w.foes[2].blocks ||
                    w.foes[1].identity==w.foes[2].identity || !w.camera_block_owned ||
                    w.tick-first_drop_tick<149) goto done;
                second_drop_tick=w.tick;
            }
            if (w.transitions&OPENING_SECOND_DROP_ENTERED)
                second_drop_entered=w.foes[2].entered && w.foes[2].grounded;
            if (w.transitions&OPENING_PASSIVE_VO2) {
                if (!second_drop_tick || w.row!=OPENING_ROW_SECOND_DROP ||
                    !w.passive_done || w.tick-voice1_tick<179 || !w.camera_block_owned)
                    goto done;
            }
            if (second_drop_entered && w.passive_done && w.row==OPENING_ROW_SECOND_DROP &&
                w.foes[1].active && w.foes[2].active && w.foes[1].hp==100 &&
                w.foes[2].hp==100 && w.blocker_count==2 && w.camera_block_owned) {
                if (!dual || (later_attackers&6u)==6u) {
                    if (dual && (motion_requests!=8 || !moved_during_vo || fabsf(w.hero.x-row4_x)<1)) {
                        fprintf(stderr,"passive dialogue did not preserve actual player movement\n");
                        goto done;
                    }
                    puts(dual ?
                        "PASS: moved during passive dialogue and took independent hits from both retained drop enemies." :
                        "PASS: passive voice did not block row 4, timeout kept live _001 while _004 entered row 6, both retain independent states.");
                    result=0;
                    goto done;
                }
            }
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
    if (argc==1) return run(false,false,false,false,false);
    if (argc==2 && !strcmp(argv[1],"--no-input")) return run(true,false,false,false,false);
    if (argc==2 && !strcmp(argv[1],"--wrong-camera")) return run(false,true,false,false,false);
    if (argc==2 && !strcmp(argv[1],"--continuation")) return run(false,false,true,false,false);
    if (argc==2 && !strcmp(argv[1],"--continuation-dual")) return run(false,false,true,true,false);
    if (argc==2 && !strcmp(argv[1],"--guard-demo")) return run(false,false,false,false,true);
    return 2;
}
