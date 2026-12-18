/* A controlled post-trigger New York enemy lane. No camera activation,
 * attack selection, token arbitration, gap avoidance, or hero defenses.
 * Link this translation unit by itself.
 */
#include "enemy_dropin.c"
#include "enemy_seek.c"
#include "controlled_enemy_attack.c"

enum MarvelFirstBugPhase { MARVEL_BUG_DROP, MARVEL_BUG_SEEK, MARVEL_BUG_ATTACK, MARVEL_BUG_DONE };
enum { MARVEL_BUG_LAND_FRAMES = 3, MARVEL_BUG_STRIKE_FRAMES = 6 };

typedef struct MarvelFirstBugConfig {
    float spawn_x, ground_z, target_x, speed, acceleration, damage;
    float land[MARVEL_BUG_LAND_FRAMES], attack[MARVEL_BUG_STRIKE_FRAMES];
    MarvelCombatBox left_box_at_zero, target;
} MarvelFirstBugConfig;

typedef struct MarvelFirstBug {
    MarvelFirstBugConfig cfg;
    MarvelDropIn drop;
    MarvelEnemySeek1D horizontal;
    MarvelControlledEnemy strike;
    size_t land_frame;
    float land_delay, destination;
    uint32_t hit_ids[1];
    size_t ledger_used;
    int32_t hero_hp;
    enum MarvelFirstBugPhase phase;
    unsigned fall_steps, land_steps, seek_steps, strike_steps;
} MarvelFirstBug;

typedef struct MarvelFirstBugWitness {
    enum MarvelFirstBugPhase phase;
    enum MarvelDropPhase drop_phase;
    float x, z, velocity_x;
    size_t frame;
    int32_t hero_hp, harm;
    bool duplicate, combat_entered;
} MarvelFirstBugWitness;

size_t marvel_first_bug_state_size(void)
{
    return sizeof(MarvelFirstBug);
}

static bool durations_valid(const float *values, size_t n)
{
    for (size_t i=0;i<n;++i)
        if (!isfinite(values[i]) || values[i] <= 0.0f)
            return false;
    return true;
}

bool marvel_first_bug_start(MarvelFirstBug *s, const MarvelFirstBugConfig *cfg,
                            int32_t hero_hp)
{
    if (!s || !cfg || hero_hp <= 0 ||
        !isfinite(cfg->spawn_x) || !isfinite(cfg->target_x) ||
        fabsf(cfg->spawn_x) > 1000000 || fabsf(cfg->target_x) > 1000000 ||
        !isfinite(cfg->speed) || cfg->speed <= 0 || cfg->speed > 10000 ||
        !isfinite(cfg->acceleration) || cfg->acceleration <= 0 ||
        !isfinite(cfg->damage) || cfg->damage < 0 || (double)cfg->damage > INT32_MAX ||
        !durations_valid(cfg->land,MARVEL_BUG_LAND_FRAMES) ||
        !durations_valid(cfg->attack,MARVEL_BUG_STRIKE_FRAMES) ||
        !cfg->target.active || !cfg->left_box_at_zero.active)
        return false;
    MarvelFirstBug fresh = {0};
    fresh.cfg = *cfg;
    if (!marvel_dropin_start(&fresh.drop,270,cfg->ground_z,800,1800) ||
        !marvel_enemy_right_close_slot(cfg->spawn_x,cfg->target_x,8,16,74,16,0,&fresh.destination) ||
        cfg->spawn_x <= fresh.destination)
        return false;
    fresh.horizontal.x = cfg->spawn_x;
    fresh.hero_hp = hero_hp;
    fresh.land_delay = cfg->land[0];
    *s = fresh;
    return true;
}

static bool move_strike_box(MarvelCombatBox *box,float x)
{
    if (!isfinite(x) || fabsf(x)>1000000)
        return false;
    const int64_t shifted=(int64_t)box->x+(int32_t)x;
    if (shifted < INT32_MIN || shifted > INT32_MAX)
        return false;
    box->x=(int32_t)shifted;
    return true;
}

bool marvel_first_bug_tick(MarvelFirstBug *s, MarvelFirstBugWitness *w)
{
    const float dt=1.0f/60.0f;
    if (!s || !w)
        return false;
    *w=(MarvelFirstBugWitness){0};
    if (s->phase == MARVEL_BUG_DROP) {
        bool clip_done=false;
        if (s->drop.phase == MARVEL_DROP_LAND) {
            enum MarvelFrameStep e=marvel_step_forward(s->cfg.land,MARVEL_BUG_LAND_FRAMES,
                &s->land_frame,&s->land_delay,dt,1);
            if (e == MARVEL_FRAME_INVALID)
                return false;
            clip_done=e==MARVEL_FRAME_END;
            ++s->land_steps;
        }
        if (marvel_dropin_update(&s->drop,true,s->drop.z==s->drop.floor,true,clip_done)) {
            w->combat_entered=true;
            s->phase=MARVEL_BUG_SEEK;
        }
        if (s->drop.phase==MARVEL_DROP_FALL) {
            if (!marvel_dropin_physics(&s->drop,dt,true))
                return false;
            ++s->fall_steps;
        }
        w->frame=s->land_frame;
    } else if (s->phase==MARVEL_BUG_SEEK) {
        if (marvel_enemy_seek1d_arrived(s->horizontal,s->destination)) {
            /* An already granted ordinary token and right-close slot. */
            MarvelEnemyGate gate = { .authority=true,.has_target=true,.slot_occupied=true,
                .slot_type=1,.needs_token=true,.ring_owner_attackable=true,.token_held=true,
                .tokens_total=3,.tokens_in_use=1,.close_to_slot=true,.selected_entry_valid=true };
            if (!marvel_controlled_enemy_begin(&s->strike,gate,s->cfg.attack,
                                              MARVEL_BUG_STRIKE_FRAMES,1,s->cfg.damage))
                return false;
            s->phase=MARVEL_BUG_ATTACK;
        } else {
            if (!marvel_enemy_seek1d_step(&s->horizontal,-1,s->cfg.speed,s->cfg.acceleration,dt))
                return false;
            ++s->seek_steps;
        }
    }
    w->phase=s->phase;
    w->drop_phase=s->drop.phase;
    w->x=s->horizontal.x;
    w->z=s->drop.z;
    w->velocity_x=s->horizontal.velocity;
    if (s->phase==MARVEL_BUG_ATTACK) {
        MarvelCombatBox boxes[MARVEL_BUG_STRIKE_FRAMES]={0};
        boxes[3]=s->cfg.left_box_at_zero;
        if (!move_strike_box(&boxes[3],s->horizontal.x))
            return false;
        MarvelHitVictim victim={s->hero_hp,false,true,s->hit_ids,s->ledger_used,1};
        MarvelEnemyAttackWitness attack;
        if (!marvel_controlled_enemy_tick(&s->strike,s->cfg.attack,boxes,s->cfg.target,&victim,dt,&attack))
            return false;
        ++s->strike_steps;
        w->frame=attack.frame;
        w->harm=attack.damage;
        w->duplicate=attack.duplicate;
        s->hero_hp=victim.hp;
        s->ledger_used=victim.used;
        if (!marvel_enemy_seek1d_step(&s->horizontal,0,s->cfg.speed,s->cfg.acceleration,dt))
            return false;
        if (attack.finished)
            s->phase=MARVEL_BUG_DONE;
    }
    w->hero_hp=s->hero_hp;
    return true;
}

#ifdef MARVEL_FIRST_BUG_SEQUENCE_TEST
#include <stdio.h>
#include <stdlib.h>
#define VERIFY(x) do { if (!(x)) { fprintf(stderr,"Bug sequence failed at %d\n",__LINE__); return EXIT_FAILURE; } } while (0)
int main(void)
{
    MarvelFirstBugConfig cfg = { 624,0,480,140,1440,10,
        {.05f,.08f,.05f}, {.05f,.15f,.03f,.05f,.07f,.07f},
        {-74,688,59,39,744,736,752,1,1,true},
        {470,688,37,56,744,736,752,1,2,true} };
    MarvelFirstBug bug;
    MarvelFirstBugWitness w;
    VERIFY(marvel_first_bug_start(&bug,&cfg,51));
    int events=0,hits=0,duplicates=0;
    for (int n=0;n<180 && bug.phase!=MARVEL_BUG_DONE;++n) {
        VERIFY(marvel_first_bug_tick(&bug,&w));
        events+=w.combat_entered;
        duplicates+=w.duplicate;
        if (w.harm) {
            VERIFY(events==1 && w.frame==3 && w.harm==10 && fabsf(w.x-561)<.004f);
            ++hits;
        }
    }
    VERIFY(bug.phase==MARVEL_BUG_DONE && bug.hero_hp==41 && events==1 && hits==1 && duplicates==2);
    VERIFY(bug.fall_steps==51 && bug.land_steps==11 && bug.seek_steps==27 && bug.strike_steps==27);
    VERIFY(marvel_first_bug_tick(&bug,&w) && !w.harm && !w.duplicate && !w.combat_entered);
    puts("PASS: controlled drop, land, approach and one strike through a single native step function.");
    return EXIT_SUCCESS;
}
#endif
