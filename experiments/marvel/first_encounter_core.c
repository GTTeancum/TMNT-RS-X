/*
 * Bounded C host/console fixture: one supported grounded Spider attack,
 * one stationary neutral victim, and an idle two-slot handoff. The caller
 * supplies decoded frame geometry and settings. No game assets are built in.
 * Compile this one fixture translation unit without separately linking its
 * component .c files. These remain independently tested by check_host.sh.
 */
#include <stdlib.h>
#include <string.h>

#include "animation_step.c"
#include "combat_overlap.c"
#include "single_hit.c"
#include "team_swap.c"
#include "ground_walk.c"

enum { FIXTURE_MAX_FRAMES = 32, FIXTURE_MAX_HITS = 64 };

typedef struct MarvelFixtureFrame {
    float duration;
    int32_t x, y, width, height;
    bool has_attack;
} MarvelFixtureFrame;

typedef struct MarvelFixtureConfig {
    int32_t victim_x, victim_y;
    int32_t hurt_x, hurt_y, hurt_w, hurt_h;
    float attacker_depth_min, attacker_depth_max;
    float victim_depth_min, victim_depth_max;
    float neutral_damage, swap_buffer;
    int32_t swap_cost;
} MarvelFixtureConfig;

typedef struct MarvelFixtureWitness {
    unsigned active_hero;
    size_t attack_frame;
    int32_t hero_hp, hero_energy, hero_ammo, victim_hp, damage;
    bool attacking, duplicate, swapped;
} MarvelFixtureWitness;

typedef struct MarvelFixtureWalkConfig {
    int32_t start_x, start_y, victim_x, victim_y;
    float speed[2], acceleration[2];
} MarvelFixtureWalkConfig;

typedef struct MarvelEncounterFixture {
    MarvelFixtureConfig config;
    MarvelFixtureFrame frames[FIXTURE_MAX_FRAMES];
    float durations[FIXTURE_MAX_FRAMES];
    size_t count, frame;
    float frame_delay, input_buffer;
    uint32_t attack_id, seen[FIXTURE_MAX_HITS];
    MarvelHitVictim victim;
    MarvelTeam team;
    bool attacking, walk_enabled;
    float walk_velocity;
    MarvelFixtureWalkConfig walk;
} MarvelEncounterFixture;

static bool bounded_geometry(int32_t x, int32_t y, int32_t w, int32_t h)
{
    return x >= -16384 && x <= 16384 && y >= -16384 && y <= 16384 &&
           w > 0 && w <= 4096 && h > 0 && h <= 4096;
}

/* Fixed neutral positions and two independently initialized hero slots
 * make it easy to notice incorrect HP/energy/ammo transfer. */
MarvelEncounterFixture *marvel_first_encounter_create(MarvelFixtureConfig config,
        const MarvelFixtureFrame *frames, size_t count)
{
    if (!frames || !count || count > FIXTURE_MAX_FRAMES ||
        !isfinite(config.neutral_damage) || config.neutral_damage < 0 ||
        !isfinite(config.swap_buffer) || config.swap_buffer <= 0 ||
        config.swap_cost < 0 ||
        !bounded_geometry(config.victim_x, config.victim_y, 1, 1) ||
        !bounded_geometry(config.hurt_x, config.hurt_y, config.hurt_w, config.hurt_h))
        return NULL;
    MarvelEncounterFixture *f = calloc(1, sizeof *f);
    if (!f)
        return NULL;
    f->config = config;
    f->count = count;
    for (size_t i = 0; i < count; ++i) {
        if (!isfinite(frames[i].duration) || frames[i].duration <= 0 ||
            (frames[i].has_attack && !bounded_geometry(frames[i].x, frames[i].y,
                                                     frames[i].width, frames[i].height))) {
            free(f);
            return NULL;
        }
        f->frames[i] = frames[i];
        f->durations[i] = frames[i].duration;
    }
    f->team = (MarvelTeam){
        {{51, 0, 2, 1.0f, false, true, true, true, 146, 123, 0, false},
         {93, 0, 9, 1.0f, false, true, true, false, 0, 0, 0, false}},
         0, 2, false
    };
    f->victim = (MarvelHitVictim){100, false, true, f->seen, 0, FIXTURE_MAX_HITS};
    return f;
}

void marvel_first_encounter_destroy(MarvelEncounterFixture *f)
{
    free(f);
}

/* Optional fixed-camera placement. Screen limits here keep the controlled
 * fixture in shot; they are not the retail Playfield collision geometry. */
bool marvel_first_encounter_enable_walk(MarvelEncounterFixture *f,
                                        MarvelFixtureWalkConfig walk)
{
    if (!f || f->attacking || f->attack_id ||
        walk.start_x < 0 || walk.start_x >= 480 || walk.victim_x < 0 ||
        walk.victim_x >= 480 || walk.start_y != walk.victim_y ||
        walk.start_y < 0 || walk.start_y >= 270)
        return false;
    for (unsigned i = 0; i < 2; ++i)
        if (!isfinite(walk.speed[i]) || walk.speed[i] <= 0 || walk.speed[i] > 4096 ||
            !isfinite(walk.acceleration[i]) || walk.acceleration[i] <= 0 ||
            walk.acceleration[i] > 32768)
            return false;
    f->walk_enabled = true;
    f->walk = walk;
    f->walk_velocity = 0.0f;
    f->team.heroes[f->team.active].x = (float)walk.start_x;
    f->team.heroes[f->team.active].y = (float)walk.start_y;
    f->config.victim_x = walk.victim_x;
    f->config.victim_y = walk.victim_y;
    return true;
}

/* Horizontal, unobstructed walk only. The simple fixture suppresses
 * movement during attacks rather than simulating retail attack physics. */
bool marvel_first_encounter_walk(MarvelEncounterFixture *f, int direction, float dt)
{
    if (!f || !f->walk_enabled)
        return false;
    if (f->attacking) {
        f->walk_velocity = 0.0f;
        return true;
    }
    unsigned hero_index = f->team.active;
    MarvelHeroSlot *hero = &f->team.heroes[hero_index];
    MarvelWalk1D sample = {hero->x, f->walk_velocity};
    if (!marvel_walk_step(&sample, direction, f->walk.speed[hero_index],
                         f->walk.acceleration[hero_index], dt))
        return false;
    if (sample.x < 0.0f || sample.x > 479.0f) {
        sample.x = sample.x < 0.0f ? 0.0f : 479.0f;
        sample.velocity = 0.0f;
    }
    hero->x = sample.x;
    f->walk_velocity = sample.velocity;
    if (direction)
        hero->facing_left = direction < 0;
    return true;
}

float marvel_first_encounter_actor_x(const MarvelEncounterFixture *f)
{
    return f ? f->team.heroes[f->team.active].x : NAN;
}

static MarvelCombatBox at(int32_t actor_x, int32_t actor_y,
        int32_t x, int32_t y, int32_t w, int32_t h, float lo, float hi,
        uint32_t actor)
{
    MarvelCombatBox b = {actor_x+x, actor_y+y, w, h, (float)actor_y,
                        (float)actor_y+lo, (float)actor_y+hi, 1u, actor, true};
    return b;
}

bool marvel_first_encounter_tick(MarvelEncounterFixture *f, float dt,
        bool attack_edge, bool swap_pressed, bool swap_held, bool swap_released,
        MarvelFixtureWitness *w)
{
    if (!f || !w || !isfinite(dt) || dt < 0.0f)
        return false;
    *w = (MarvelFixtureWitness){0};
    f->input_buffer = marvel_update_swap_buffer(f->input_buffer, dt,
        f->config.swap_buffer, swap_pressed, swap_held, false, false);
    if (!f->attacking) {
        bool buffered = f->input_buffer > 0;
        bool had_buffer = buffered;
        enum MarvelSwapResult result = marvel_ground_tap_swap(&f->team, &buffered,
            swap_released, false, true, false, false, f->config.swap_cost);
        if (had_buffer && !buffered)
            f->input_buffer = 0.0f;
        w->swapped = result == MARVEL_SWAP_ACCEPTED;
        if (w->swapped)
            f->walk_velocity = 0.0f;
        if (!w->swapped && f->team.active == 0 && attack_edge) {
            if (f->attack_id == UINT32_MAX)
                return false;
            ++f->attack_id;
            f->frame = 0;
            f->frame_delay = f->durations[0];
            f->attacking = true;
        }
    }

    MarvelHeroSlot *hero = &f->team.heroes[f->team.active];
    w->active_hero = f->team.active;
    w->hero_hp = hero->hp; w->hero_energy = hero->energy; w->hero_ammo = hero->ammo;
    w->attacking = f->attacking;
    w->attack_frame = f->attacking ? f->frame : 0;
    if (f->attacking) {
        MarvelFixtureFrame a = f->frames[f->frame];
        if (a.has_attack) {
            MarvelFixtureConfig c = f->config;
            int32_t box_x = hero->facing_left ? -a.width-a.x : a.x;
            MarvelCombatBox attack = at((int32_t)hero->x, (int32_t)hero->y,
                box_x, a.y, a.width, a.height, c.attacker_depth_min, c.attacker_depth_max, 1);
            MarvelCombatBox target = at(c.victim_x, c.victim_y,
                c.hurt_x, c.hurt_y, c.hurt_w, c.hurt_h, c.victim_depth_min, c.victim_depth_max, 2);
            if (marvel_combat_overlap(attack, target, true)) {
                enum MarvelHitStatus h = marvel_accept_single_hit(&f->victim, f->attack_id,
                    c.neutral_damage, &w->damage);
                if (h == MARVEL_HIT_INVALID)
                    return false;
                w->duplicate = h == MARVEL_HIT_DUPLICATE;
            }
        }
        enum MarvelFrameStep s = marvel_step_forward(f->durations, f->count,
            &f->frame, &f->frame_delay, dt, 1.0f);
        if (s == MARVEL_FRAME_INVALID)
            return false;
        if (s == MARVEL_FRAME_END)
            f->attacking = false;
    }
    w->victim_hp = f->victim.hp;
    /* Clean fixture uses a non-frozen PostTick. Visual exit is separate;
     * the old actor remains active until the scene explicitly retires it. */
    f->team.just_swapped = false;
    return true;
}
