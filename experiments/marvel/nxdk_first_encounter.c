/*
 * Standalone Xbox first-hit/swap input fixture. The matched MVF1/MVC1
 * inputs come from the owner's private game copy and are read-only.
 * No level gameplay, enemy AI, audio, saves, or gameplay parity claim.
 */
#define MVF_PAD
#define main marvel_unused_static_viewer
#include "nxdk_sprite_viewer.c"
#undef main
#include <errno.h>
#include "first_encounter_core.c"

#define SCENE_FILE "D:\\marvel\\encounter.mvc"
static bool needs_walk_visual;

static uint32_t mvc_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}

static int32_t mvc_i32(const uint8_t *p)
{
    uint32_t raw = mvc_u32(p);
    int32_t n;
    memcpy(&n, &raw, sizeof n);
    return n;
}

static float mvc_float(const uint8_t *p)
{
    uint32_t raw = mvc_u32(p);
    float n;
    memcpy(&n, &raw, sizeof n);
    return n;
}

static MarvelEncounterFixture *open_encounter(unsigned page_count, size_t *attack_count)
{
    FILE *fp = fopen(SCENE_FILE, "rb");
    if (!fp)
        return NULL;
    MarvelEncounterFixture *fixture = NULL;
    uint8_t h[60];
    if (fread(h, 1, sizeof h, fp) != sizeof h || memcmp(h, "MVC1", 4))
        goto done;
    unsigned n = u16le(h+4), flags = u16le(h+6);
    if (!n || n > 28 || flags > 1 || page_count > MAX_FRAMES ||
        (flags ? page_count <= n+4 : page_count != n+4))
        goto done;

    MarvelFixtureConfig cfg = {
        mvc_i32(h+8), mvc_i32(h+12), mvc_i32(h+16),
        mvc_i32(h+20), mvc_i32(h+24), mvc_i32(h+28),
        mvc_float(h+32), mvc_float(h+36), mvc_float(h+40),
        mvc_float(h+44), mvc_float(h+48), mvc_float(h+52), mvc_i32(h+56)
    };
    MarvelFixtureFrame frames[28] = {{0}};
    unsigned strikes = 0;
    for (unsigned i = 0; i < n; ++i) {
        uint8_t f[24];
        if (fread(f, 1, sizeof f, fp) != sizeof f || mvc_u32(f+20) > 1)
            goto done;
        frames[i] = (MarvelFixtureFrame){
            mvc_float(f), mvc_i32(f+4), mvc_i32(f+8), mvc_i32(f+12),
            mvc_i32(f+16), mvc_u32(f+20) == 1
        };
        strikes += frames[i].has_attack;
    }
    if (strikes != 1 || fgetc(fp) != EOF || ferror(fp))
        goto done;
    fixture = marvel_first_encounter_create(cfg, frames, n);
    if (fixture) {
        *attack_count = n;
        needs_walk_visual = flags == 1;
    }
done:
    fclose(fp);
    return fixture;
}

#define WALK_FILE "D:\\marvel\\walk.mvw"

static int open_walk(MarvelEncounterFixture *f)
{
    FILE *fp = fopen(WALK_FILE, "rb");
    if (!fp)
        return errno == ENOENT ? 0 : -1;
    uint8_t b[40];
    bool valid = fread(b, 1, sizeof b, fp) == sizeof b &&
                 !memcmp(b, "MVW1", 4) && u16le(b+4) == 1 && !u16le(b+6) &&
                 fgetc(fp) == EOF && !ferror(fp);
    fclose(fp);
    if (!valid)
        return -1;
    MarvelFixtureWalkConfig walk = {
        mvc_i32(b+8), mvc_i32(b+12), mvc_i32(b+16), mvc_i32(b+20),
        {mvc_float(b+24), mvc_float(b+28)},
        {mvc_float(b+32), mvc_float(b+36)}
    };
    return marvel_first_encounter_enable_walk(f, walk) ? 1 : -1;
}

#define WALK_ANIM_FILE "D:\\marvel\\walk_anim.mva"
typedef struct WalkVisual {
    unsigned count[4];
    size_t page[4], current;
    float duration[4][8], remaining;
    unsigned hero, loop;
    bool started;
} WalkVisual;

static bool open_walk_visual(WalkVisual *v, size_t first, size_t total)
{
    FILE *fp = fopen(WALK_ANIM_FILE, "rb");
    if (!fp)
        return false;
    uint8_t h[12], field[4];
    bool ok = false;
    if (fread(h, 1, sizeof h, fp) != sizeof h || memcmp(h, "MVA1", 4))
        goto done;
    for (unsigned i = 0; i < 4; ++i) {
        v->count[i] = u16le(h+4+2*i);
        v->page[i] = first;
        if (!v->count[i] || v->count[i] > 8 || first+v->count[i] > total)
            goto done;
        first += v->count[i];
        for (unsigned j = 0; j < v->count[i]; ++j) {
            if (fread(field, 1, sizeof field, fp) != sizeof field)
                goto done;
            v->duration[i][j] = mvc_float(field);
            if (!isfinite(v->duration[i][j]) || v->duration[i][j] <= 0 || v->duration[i][j] > 4)
                goto done;
        }
    }
    ok = first == total && fgetc(fp) == EOF && !ferror(fp);
done:
    fclose(fp);
    return ok;
}

/* This clean isolated path switches straight to idle at release; it does
 * not model the retail sprint double-tap animation guard. */
static size_t walk_page(WalkVisual *v, unsigned hero, bool moving, float dt)
{
    if (!needs_walk_visual || !moving) {
        v->started = false;
        return 0;
    }
    if (!v->started || v->hero != hero) {
        v->started = true; v->hero = hero; v->loop = 0;
        v->current = 0; v->remaining = v->duration[hero*2][0];
    }
    unsigned seq = hero*2 + v->loop;
    size_t page = v->page[seq] + v->current;
    enum MarvelFrameStep step = marvel_step_forward(v->duration[seq], v->count[seq],
        &v->current, &v->remaining, dt, 1.0f);
    if (step == MARVEL_FRAME_END) {
        v->loop = 1;
        v->current = 0;
        v->remaining = v->duration[hero*2+1][0];
    }
    return page;
}

enum { GROUND_W = 480, GROUND_H = 270 };
#define GROUND_FILE "D:\\marvel\\ground.mvg"

/* An absent background selects the plain test floor. A malformed optional
 * file is an input error, not a silent substitute for valid art. */
static int open_ground(uint32_t **ground)
{
    FILE *fp = fopen(GROUND_FILE, "rb");
    if (!fp)
        return errno == ENOENT ? 0 : -1;
    uint8_t h[8], row[GROUND_W * 4];
    uint32_t *colors = NULL;
    if (fread(h, 1, sizeof h, fp) != sizeof h || memcmp(h, "MVG1", 4) ||
        u16le(h+4) != GROUND_W || u16le(h+6) != GROUND_H)
        goto invalid;
    colors = malloc((size_t)GROUND_W * GROUND_H * sizeof *colors);
    if (!colors)
        goto invalid;
    for (unsigned y = 0; y < GROUND_H; ++y) {
        if (fread(row, 1, sizeof row, fp) != sizeof row)
            goto invalid;
        for (unsigned x = 0; x < GROUND_W; ++x) {
            const uint8_t *p = row + 4*x;
            if (p[3] != 255)
                goto invalid;
            colors[y*GROUND_W+x] = 0xff000000u | (uint32_t)p[0]<<16 |
                                   (uint32_t)p[1]<<8 | p[2];
        }
    }
    if (fgetc(fp) != EOF || ferror(fp))
        goto invalid;
    fclose(fp);
    *ground = colors;
    return 1;
invalid:
    free(colors);
    fclose(fp);
    return -1;
}

static void meter(uint32_t *fb, int x, int y, int hp, uint32_t c)
{
    int filled = hp < 0 ? 0 : hp > 100 ? 100 : hp;
    for (int j = y; j < y+5; ++j)
        for (int i = 0; i < 100; ++i)
            fb[j*SCREEN_W+x+i] = i < filled ? c : 0xff101724u;
}

static void blit_hero(uint32_t *fb, const Frame *frame, int x, int y, bool flipped)
{
    if (!flipped) {
        blit(fb, frame, x, y);
        return;
    }
    const int left = x - (int)frame->w - frame->x;
    for (unsigned row = 0; row < frame->h; ++row) {
        int dy = y + frame->y + (int)row;
        if ((unsigned)dy >= SCREEN_H)
            continue;
        for (unsigned col = 0; col < frame->w; ++col) {
            int dx = left + (int)col;
            if ((unsigned)dx >= SCREEN_W)
                continue;
            const uint8_t *p = frame->rgba + 4*(row*frame->w+frame->w-1-col);
            if (p[3])
                fb[(unsigned)dy*SCREEN_W+(unsigned)dx] =
                    0xff000000u | (uint32_t)p[0]<<16 | (uint32_t)p[1]<<8 | p[2];
        }
    }
}

static void draw_encounter(uint32_t *fb, const Frame *frames, size_t attacks,
        const MarvelEncounterFixture *f, MarvelFixtureWitness w, const uint32_t *ground, size_t pose)
{
    for (int y = 0; y < SCREEN_H; ++y)
        for (int x = 0; x < SCREEN_W; ++x)
            fb[y*SCREEN_W+x] = y == 300 ? 0xff65748au :
                                        y < 300 ? 0xff171f2eu : 0xff263240u;
    const MarvelHeroSlot *hero = &f->team.heroes[w.active_hero];
    size_t bug = attacks + (w.victim_hp < 100 ? 2 : 1);
    size_t player = w.active_hero ? attacks+3 : (w.attacking ? w.attack_frame+1 : 0);
    if (pose) player = pose;
    int base_x = 120, base_y = f->walk_enabled ? 300 - f->walk.start_y : 177;
    if (ground) {
        const int left = (SCREEN_W - GROUND_W) / 2;
        const int top = (SCREEN_H - GROUND_H) / 2;
        for (size_t y = 0; y < GROUND_H; ++y)
            memcpy(fb+(top+y)*SCREEN_W+left, ground+y*GROUND_W, GROUND_W*sizeof *fb);
        base_x = left;
        /* Place controlled fixture feet on the authored Y=209 street line. */
        base_y = f->walk_enabled ? top : top + (209 - 123);
    }
    blit(fb, &frames[bug], base_x+f->config.victim_x, base_y+f->config.victim_y);
    blit_hero(fb, &frames[player], base_x+(int)hero->x, base_y+(int)hero->y, hero->facing_left);
    meter(fb, 180, 70, w.hero_hp, w.active_hero ? 0xff59aff0u : 0xffe75462u);
    meter(fb, 365, 70, w.victim_hp, 0xffdfa141u);
    XVideoFlushFB();
}

int main(void)
{
    if (!XVideoSetMode(SCREEN_W, SCREEN_H, 32, REFRESH_DEFAULT))
        return 1;
    uint32_t *fb = (uint32_t *)XVideoGetFB();
    if (!fb)
        return 2;
    Frame frames[MAX_FRAMES] = {{0}};
    unsigned pages = 0;
    const char *error = load_strip(frames, &pages);
    size_t attacks = 0;
    MarvelEncounterFixture *f = error ? NULL : open_encounter(pages, &attacks);
    if (!f) {
        debugPrint("Marvel fixture: %s\n", error ? error : "invalid private encounter sidecar");
        for (;;) Sleep(100);
    }
    if (open_walk(f) < 0) {
        debugPrint("Marvel fixture: invalid walking sidecar\n");
        for (;;) Sleep(100);
    }
    WalkVisual walk_art = {0};
    if (needs_walk_visual && (!f->walk_enabled || !open_walk_visual(&walk_art, attacks+4, pages))) {
        debugPrint("Marvel fixture: invalid walking visual sidecar\n");
        for (;;) Sleep(100);
    }
    uint32_t *ground = NULL;
    if (open_ground(&ground) < 0) {
        debugPrint("Marvel fixture: invalid optional ground sidecar\n");
        for (;;) Sleep(100);
    }
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) != 0) {
        debugPrint("Marvel fixture: controller/timer initialization failed\n");
        for (;;) Sleep(100);
    }

    SDL_GameController *pad = NULL;
    bool armed = false, was_attack = false, was_swap = false;
    bool attack_edge = false, swap_pressed = false, swap_released = false;
    unsigned neutral_samples = 0;
    uint32_t last = SDL_GetTicks();
    double acc = 1.0 / 60.0;
    MarvelFixtureWitness old = {0};
    bool drawn = false;
    int old_x = 0;
    size_t old_pose = 0;
    bool old_facing = false;
    for (;;) {
        static SDL_Event event;
        while (SDL_PollEvent(&event)) {}
        if (pad && !SDL_GameControllerGetAttached(pad)) {
            SDL_GameControllerClose(pad);
            pad = NULL;
            armed = was_attack = was_swap = attack_edge = swap_pressed = swap_released = false;
            neutral_samples = 0;
            f->input_buffer = 0;
        }
        if (!pad)
            pad = find_pad();
        int direction = 0;
        if (pad) {
            bool x = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_X) != 0;
            /* Prototype threshold; Xbox-style action matches retail. */
            bool lt = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16384;
            if (!armed) {
                neutral_samples = (x || lt) ? 0 : neutral_samples + 1;
                if (neutral_samples >= 12)
                    armed = true;
            } else {
                attack_edge |= x && !was_attack;
                swap_pressed |= lt && !was_swap;
                swap_released |= !lt && was_swap;
                was_attack = x;
                was_swap = lt;
                int ax = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX);
                int dpad = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) -
                           SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT);
                int combined = (ax > 16384) - (ax < -16384) + dpad;
                direction = (combined > 0) - (combined < 0);
            }
        }
        uint32_t now = SDL_GetTicks(), delta = now - last;
        last = now;
        acc += (delta > 50 ? 50 : delta) / 1000.0;
        while (acc >= 1.0 / 60.0) {
            MarvelFixtureWitness w;
            acc -= 1.0 / 60.0;
            if (f->walk_enabled && !marvel_first_encounter_walk(f, direction, 1.0f/60.0f)) {
                debugPrint("Marvel walking fixture failed\n");
                for (;;) Sleep(100);
            }
            if (!marvel_first_encounter_tick(f, 1.0f/60.0f, attack_edge,
                    swap_pressed, was_swap, swap_released, &w)) {
                debugPrint("Marvel fixture state failed\n");
                for (;;) Sleep(100);
            }
            attack_edge = swap_pressed = swap_released = false;
            int hero_x = (int)f->team.heroes[w.active_hero].x;
            bool facing = f->team.heroes[w.active_hero].facing_left;
            size_t pose = walk_page(&walk_art, w.active_hero,
                direction && !w.attacking && !w.swapped, 1.0f/60.0f);
            if (!drawn || old_x != hero_x || old_pose != pose ||
                    old_facing != facing || old.active_hero != w.active_hero ||
                    old.attacking != w.attacking || old.attack_frame != w.attack_frame ||
                    old.victim_hp != w.victim_hp || old.hero_hp != w.hero_hp) {
                draw_encounter(fb, frames, attacks, f, w, ground, pose);
                drawn = true;
            }
            old = w;
            old_x = hero_x;
            old_pose = pose;
            old_facing = facing;
        }
        Sleep(4);
    }
}
