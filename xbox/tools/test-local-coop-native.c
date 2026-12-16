/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Private fixture, never part of a game build. All actions enter via SDL
 * devices. Read-only observers inspect the real game. Optional hotplug proof
 * supplies a known virtual identity at the native/XID adapter boundary. */
#include <SDL.h>
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "camblock.h"
#include "hud.h"
#include "player.h"
#include "scene.h"
#include "tmnx-pad-state.h"

enum { BOOT, TITLE, MENU, TUTORIAL, SELECT, ENTER, PLAY };
enum { JOIN, CHOOSE, COLOR, WAIT_SPAWN, READY };
enum { SEEK, ARMED, DIFFERENT, SETTLE, REPLUG_BEGIN, REPLUG_DROP, REPLUG_ATTACH,
       REPLUG_HELD, REPLUG_NEUTRAL, REPLUG_RESUME, DONE };
enum { PADS = 4 };
enum { FIXTURE_VID = 0x1209, FIXTURE_PID = 0xc840 };
#define BUTTON(k) (UINT32_C(1) << SDL_CONTROLLER_BUTTON_##k)

static SDL_Joystick* pad[PADS];
static SDL_JoystickID ids[PADS];
static const uint32_t differentButtons[PADS] = {
    BUTTON(DPAD_RIGHT) | BUTTON(B), BUTTON(DPAD_LEFT) | BUTTON(Y),
    BUTTON(DPAD_UP) | BUTTON(X), BUTTON(DPAD_DOWN) | BUTTON(A)
};
static const unsigned differentActions[PADS] = {
    PLAYER_BUTTON_JUMP, PLAYER_BUTTON_ATTACK, PLAYER_BUTTON_SPECIAL, PLAYER_BUTTON_BACKFLIP
};
static const int differentDpad[PADS][2] = {{1,0}, {-1,0}, {0,1}, {0,-1}};
static unsigned chosen, wanted, memberSeat[PADS], rosterMask;
static int replugSeat = -1;
static unsigned replugHeldObservations;
static bool replugDone, capturedDrop;
static unsigned phase, step, poll, phaseStart, selectReady, playStart, armedAt, differentAt;
static unsigned joined, role, captured, cameraProof, lastPlayLog;
static int menuKey, menuSeat;
static const Player* slots[PADS];
static int gateAtCapture = -1, waveAtCapture = -1;
static unsigned suiteMask = 0;
static FILE* proof;

static void setPhase(unsigned value)
{
    if (phase == value) return;
    phase = value;
    phaseStart = poll;
    printf("native phase=%u SDL polls=%u\n", phase, poll);
    fflush(stdout);
}

int __real_SDL_Init(Uint32 flags);
void __real_SDL_GameControllerUpdate(void);

static unsigned envNum(const char* key, unsigned fallback)
{
    const char* s = getenv(key);
    if (!s) return fallback;
    char* end;
    const unsigned long n = strtoul(s, &end, 10);
    assert(end != s && !*end && n <= 15);
    return (unsigned)n;
}

/* Used only by a native observer-copy when --replug-seat is set. Product
 * numbers in this fixture stand for known test root ports. This never
 * promises that real nxdk/SDL recognizes a port, hub or adapter. */
unsigned proofPort(int device)
{
    if (!SDL_JoystickIsVirtual(device) || SDL_JoystickGetDeviceVendor(device) != FIXTURE_VID) return 0;
    const int v = SDL_JoystickGetDeviceProduct(device) - FIXTURE_PID;
    return v >= 0 && v < PADS ? (unsigned)v + 1u : 0;
}

static void attach(unsigned i)
{
    SDL_VirtualJoystickDesc d = { 0 };
    d.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
    d.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
    d.naxes = SDL_CONTROLLER_AXIS_MAX;
    d.nbuttons = SDL_CONTROLLER_BUTTON_MAX;
    d.vendor_id = FIXTURE_VID;
    d.product_id = (Uint16)(FIXTURE_PID + i);
    d.button_mask = (UINT32_C(1) << SDL_CONTROLLER_BUTTON_MAX) - 1;
    d.axis_mask = (UINT32_C(1) << SDL_CONTROLLER_AXIS_MAX) - 1;
    d.name = "TMNT independent local verification pad";
    const int dev = SDL_JoystickAttachVirtualEx(&d);
    assert(dev >= 0 && SDL_JoystickIsVirtual(dev) && SDL_IsGameController(dev));
    assert((pad[i] = SDL_JoystickOpen(dev)) != NULL);
    ids[i] = SDL_JoystickInstanceID(pad[i]);
    assert(ids[i] >= 0);
    for (unsigned j = 0; j < PADS; j++)
        if (j != i && pad[j]) assert(ids[j] != ids[i]);
    fprintf(proof, "seat %u: distinct SDL device %d, instance %d\n", i + 1, dev, ids[i]);
    assert(SDL_JoystickSetVirtualAxis(pad[i], SDL_CONTROLLER_AXIS_TRIGGERLEFT, SDL_JOYSTICK_AXIS_MIN) == 0);
    assert(SDL_JoystickSetVirtualAxis(pad[i], SDL_CONTROLLER_AXIS_TRIGGERRIGHT, SDL_JOYSTICK_AXIS_MIN) == 0);
}

static void detach(unsigned i)
{
    const SDL_JoystickID id = ids[i];
    for (int dev = 0; dev < SDL_NumJoysticks(); dev++) {
        if (SDL_JoystickGetDeviceInstanceID(dev) != id) continue;
        assert(SDL_JoystickIsVirtual(dev) && proofPort(dev) == i + 1u);
        assert(SDL_JoystickDetachVirtual(dev) == 0);
        SDL_JoystickClose(pad[i]);
        pad[i] = NULL;
        fprintf(proof, "SDL detached held pad on seat %u instance %d, existing party still in combat\n", i + 1u, id);
        return;
    }
    assert(!"previously attached fixture device disappeared");
}

int __wrap_SDL_Init(Uint32 flags)
{
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    int rc = __real_SDL_Init(flags);
    if (rc || !(flags & SDL_INIT_GAMECONTROLLER) || proof) return rc;
    proof = fopen("party-proof.txt", "wx");
    assert(proof);
    setvbuf(proof, NULL, _IOLBF, 0);
    fprintf(proof, "Linux SDL %d.%d.%d test fixtures; no physical Xbox controller or XBE\n",
            SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_PATCHLEVEL);
    assert(!SDL_NumJoysticks()); /* Never touch a real host device. */
    chosen = envNum("TMNX_TEST_ROSTER", 15);
    replugSeat = (int)envNum("TMNX_TEST_REPLUG", 0) - 1;
    assert((chosen & 1u) && (replugSeat == -1 ||
           (replugSeat > 0 && replugSeat < PADS && (chosen & (1u << replugSeat)))));
    for (unsigned i = 0; i < PADS; i++) {
        attach(i);
        if (chosen & (1u << i)) memberSeat[wanted++] = i;
    }
    assert(wanted >= 2 && wanted <= PADS);
    rosterMask = (1u << wanted) - 1u;
    fprintf(proof, "expect %u members, physical-seat fixture mask=%#x; inactive seats stay unjoined\n", wanted, chosen);
    if (replugSeat >= 0) fputs("root-port identity is supplied by the fixture; SDL events and game lifecycle remain live\n", proof);
    return rc;
}

void __wrap_SDL_GameControllerUpdate(void)
{
    if (!proof) { __real_SDL_GameControllerUpdate(); return; }
    uint32_t held[PADS] = {0};
    poll++;
    const bool pulse = (poll - phaseStart) % 18 == 5;
    if (phase == BOOT && poll % 32 == 8) held[0] = BUTTON(A);
    if (phase == TUTORIAL) held[0] = BUTTON(START); /* ordinary in-game Hold to Skip */
    if (phase == ENTER && poll - phaseStart < 288) held[0] = BUTTON(START); /* optional Story cinematic only */
    if (phase == PLAY && step == SEEK)
        for (unsigned i = 0; i < wanted; i++) held[memberSeat[i]] = BUTTON(DPAD_RIGHT);
    if (phase == PLAY && step == ARMED && poll - armedAt >= 5) {
        for (unsigned i = 0; i < wanted; i++) held[memberSeat[i]] = differentButtons[memberSeat[i]];
    }
    if (phase == PLAY && step >= REPLUG_BEGIN && step <= REPLUG_RESUME) {
        assert(replugSeat > 0 && replugSeat < PADS);
        if (step == REPLUG_DROP && pad[replugSeat]) detach((unsigned)replugSeat);
        if (step == REPLUG_ATTACH) {
            assert(!pad[replugSeat] && capturedDrop);
            const SDL_JoystickID previous = ids[replugSeat];
            attach((unsigned)replugSeat);
            assert(previous != ids[replugSeat]);
            step = REPLUG_HELD;
        }
        for (unsigned i = 0; i < wanted; i++) held[memberSeat[i]] = differentButtons[memberSeat[i]];
        held[replugSeat] = step == REPLUG_DROP || step == REPLUG_NEUTRAL ? 0 : BUTTON(Y);
    }
    if (phase >= TITLE && phase <= SELECT && menuSeat >= 0 && pulse)
        held[menuSeat] |= UINT32_C(1) << menuKey;
    for (unsigned i = 0; i < PADS; i++) {
        if (!pad[i]) continue;
        for (unsigned b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++)
            assert(SDL_JoystickSetVirtualButton(pad[i], (int)b, (held[i] >> b) & 1u) == 0);
    }
    __real_SDL_GameControllerUpdate();
}

/* These inspections suggest only controller input for the next update. They
 * do not jump through a menu, install a hero, spawn a wave or edit a scene. */
void proofFront(int pane, int enabled, int differentMode, const int* state)
{
    const bool changed = phase != (unsigned)pane;
    setPhase((unsigned)pane);
    menuSeat = -1;
    if (phase == ENTER && changed) {
        assert(differentMode == (int)wanted && joined == chosen && captured == 1 && state);
        for (unsigned i = 0; i < wanted; i++) assert(state[i] == (int)memberSeat[i]);
        fprintf(proof, "original Story front end handed %u members in physical-seat order to gameRunParty\n", wanted);
    }
    if (!enabled) return;
    if (phase == TITLE || phase == MENU) {
        menuSeat = 0;
        menuKey = differentMode ? SDL_CONTROLLER_BUTTON_DPAD_UP : SDL_CONTROLLER_BUTTON_A;
    }
    if (phase != SELECT) return;
    int first = -1;
    for (unsigned i = 0; i < PADS; i++) {
        assert(state[i] >= JOIN && state[i] <= READY);
        if (!(chosen & (1u << i))) {
            assert(state[i] == JOIN);
            continue;
        }
        if (state[i] != READY && first < 0) first = (int)i;
        if (state[i] == READY && !(joined & (1u << i))) {
            joined |= 1u << i;
            fprintf(proof, "original character selected and ready on slot %u at SDL poll %u\n", i + 1, poll);
        }
    }
    if (first >= 0) {
        menuSeat = first;
        menuKey = state[first] == JOIN ? SDL_CONTROLLER_BUTTON_START : SDL_CONTROLLER_BUTTON_A;
        return;
    }
    if (!selectReady) selectReady = poll;
    if (!captured && poll - selectReady >= 64) role = 1;
    if (captured == 1 && poll - selectReady >= 74) {
        menuSeat = 0;
        menuKey = SDL_CONTROLLER_BUTTON_START;
    }
}

void proofInput(const Scene* scene, const PlayerInput* frame)
{
    const bool first = step == ARMED && poll - armedAt >= 5;
    if (!first && !(step >= REPLUG_BEGIN && step <= REPLUG_RESUME)) return;
    assert(scene->playerCount == (int)wanted && scene->localPlayerCount == wanted);
    int reconnect = -1;
    for (unsigned i = 0; i < wanted; i++) {
        const unsigned seat = memberSeat[i];
        const Player* p = scenePlayerById(scene, i);
        assert(p && p == slots[i] && p->c.obj.active && p->in == frame + i);
        if (!first && seat == (unsigned)replugSeat) { reconnect = (int)i; continue; }
        assert(frame[i].digitalX == differentDpad[seat][0] && frame[i].digitalY == differentDpad[seat][1]);
        assert(frame[i].held == differentActions[seat]);
        if (first) {
            assert(frame[i].pressed == differentActions[seat]);
            fprintf(proof, "E1 independent action: P%u from seat %u %-10s digital=(%.0f,%.0f) held=%u pressed=%u\n",
                    i + 1, seat + 1, p->chr->name, frame[i].digitalX, frame[i].digitalY, frame[i].held, frame[i].pressed);
        }
    }
    if (first) {
        step = DIFFERENT;
        differentAt = poll;
        return;
    }
    assert(reconnect >= 0);
    const PlayerInput* in = frame + reconnect;
    const TmnxPadSample sample = tmnxPadRead((unsigned)replugSeat);
    assert(!in->digitalX && !in->digitalY && !in->analogX && !in->analogY);
    if (step == REPLUG_BEGIN || step == REPLUG_RESUME) {
        assert(sample.attached && in->held == PLAYER_BUTTON_ATTACK && in->pressed == PLAYER_BUTTON_ATTACK);
        if (step == REPLUG_BEGIN) {
            step = REPLUG_DROP;
        } else {
            assert(replugHeldObservations == 8 && capturedDrop);
            fprintf(proof, "PASS virtual physical identity: P%d same actor, seat %d new instance %d after held-input "
                    "gate, release and fresh attack; other pads retained their distinct actions throughout\n",
                    reconnect + 1, replugSeat + 1, ids[replugSeat]);
            replugDone = true;
            differentAt = poll;
            step = SETTLE;
        }
    } else {
        assert(!in->held && !in->pressed);
        if (step == REPLUG_DROP && !sample.attached) {
            assert(!pad[replugSeat]);
            step = REPLUG_ATTACH;
        } else if (step == REPLUG_HELD && sample.attached) {
            assert(SDL_JoystickGetButton(pad[replugSeat], SDL_CONTROLLER_BUTTON_Y) == 1);
            if (++replugHeldObservations == 8) step = REPLUG_NEUTRAL;
        } else if (step == REPLUG_NEUTRAL) {
            assert(sample.attached && SDL_JoystickGetButton(pad[replugSeat], SDL_CONTROLLER_BUTTON_Y) == 0);
            step = REPLUG_RESUME;
        }
    }
}

static void failHud(void)
{
    fputs("on-screen HUD zones did not resolve to distinct original panels\n", stderr);
    abort();
}

void proofScene(const Scene* s, const StageCamera* cam, float viewX, float viewY, Hud* const* h,
                unsigned inScene, int ordinary)
{
    if (!ordinary || s->stageNumber != 1 || inScene != rosterMask || s->playerCount != (int)wanted)
        return;
    float minX = INFINITY, maxX = -INFINITY, minY = INFINITY, maxY = -INFINITY;
    unsigned controls = 0;
    for (unsigned i = 0; i < wanted; i++) {
        const Player* p = scenePlayerById(s, i);
        assert(p && p->chr);
        if (playerHasControl(p)) controls |= 1u << i;
        if (slots[i]) assert(slots[i] == p);
        for (unsigned j = 0; j < i; j++) assert(strcmp(s->localPlayers[j]->chr->name, p->chr->name));
        if (playerShouldCameraTarget(p) && p->c.obj.active) {
            minX = fminf(minX, p->c.obj.pos.x); maxX = fmaxf(maxX, p->c.obj.pos.x);
            minY = fminf(minY, p->c.obj.pos.y - p->c.floorHeight);
            maxY = fmaxf(maxY, p->c.obj.pos.y - p->c.floorHeight);
        }
    }
    assert(!scenePlayerById(s, (int)wanted));
    if (phase != PLAY && controls == rosterMask) {
        setPhase(PLAY);
        playStart = poll;
        fprintf(proof, "ordinary authored Story E1 spawn:");
        for (unsigned i = 0; i < wanted; i++) {
            slots[i] = scenePlayerById(s, i);
            fprintf(proof, " %s%s(seat %u)", i ? "/ " : "", slots[i]->chr->name, memberSeat[i] + 1);
        }
        fputc('\n', proof);
    }
    if (phase != PLAY) return;
    if (!s->frozeThisFrame && !cam->takenOver && maxX - minX > 8 &&
        fabsf(cam->targetX - (minX + maxX) * .5f) < 0.125f &&
        fabsf(cam->targetY - (minY + maxY) * .5f) < 0.125f &&
        cam->targetX > minX + 1 && cam->targetX < maxX - 1) {
        if (!cameraProof) fprintf(proof, "live shared camera target %.2f between party x=%.2f..%.2f; crop=(%.2f,%.2f)\n",
                                 cam->targetX, minX, maxX, viewX, viewY);
        cameraProof++;
    }
    const CamBlock* b = (const CamBlock*)s->currentCameraBlock;
    int enemies = 0;
    for (int i = 0; i < s->objectCount; i++) {
        const SceneObject* o = s->objects[i];
        if (o->kind == OBJ_ENEMY && o->active && o->visibleOnScreen) enemies++;
    }
    if (lastPlayLog + 240 < poll) {
        lastPlayLog = poll;
        printf("E1 occupied=%d ctrl=%x gate=%d wave=%d party x=%.1f..%.1f camera proof=%u step=%u\n",
               enemies, controls, b ? b->obj.index : -1, b ? b->currentWaveIndex : -1,
               minX, maxX, cameraProof, step);
        fflush(stdout);
    }
    if (step == SEEK && poll > playStart + 5 && cameraProof && controls == rosterMask && enemies > 0 && b &&
        b->state == CAMBLOCK_ACTIVE && b->currentWaveIndex >= 0) {
        assert(s->story && s->localPlayerCount == wanted && b->difficulty == (wanted == PADS ? 4 : 2));
        gateAtCapture = b->obj.index;
        waveAtCapture = b->currentWaveIndex;
        const LvlWave* wave = &b->waves[waveAtCapture];
        assert(wave->availableDifficulty & b->difficulty);
        suiteMask = (unsigned)b->difficulty;
        step = ARMED;
        armedAt = poll;
        fprintf(proof, "authored block %d wave %d group %d category=%#x available=%#x verified; visible enemies=%d\n",
                gateAtCapture, waveAtCapture, wave->group, suiteMask, (unsigned)wave->availableDifficulty, enemies);
        return;
    }
    if (step == REPLUG_ATTACH && !capturedDrop) {
        assert(b && b->obj.index == gateAtCapture && enemies > 0);
        role = 3;
        return;
    }
    if (step == DIFFERENT) step = SETTLE;
    if (step != SETTLE || poll - differentAt < 16 || !b || b->obj.index != gateAtCapture || enemies == 0)
        return;
    if (replugSeat >= 0 && !replugDone) {
        step = REPLUG_BEGIN;
        return;
    }
    float boxes[PADS][4];
    for (unsigned i = 0; i < wanted; i++) {
        float* q = boxes[i];
        if (!hudPanelZone(h[i], &q[0], &q[1], &q[2], &q[3]) ||
            q[0] < 0 || q[1] < 0 || q[0]+q[2] > 400 || q[1]+q[3] > 240) failHud();
        for (unsigned j = 0; j < i; j++) {
            const float* a = boxes[j];
            if (fminf(q[0]+q[2],a[0]+a[2]) > fmaxf(q[0],a[0]) &&
                fminf(q[1]+q[3],a[1]+a[3]) > fmaxf(q[1],a[1])) failHud();
        }
        const Player* p = slots[i];
        fprintf(proof, "P%u HUD zone (%.0f,%.0f %.0fx%.0f) actor %s at (%.1f,%.1f) hp=%d\n",
                i+1, q[0], q[1], q[2], q[3], p->chr->name, p->c.obj.pos.x, p->c.obj.pos.y, p->c.hp);
    }
    step = DONE;
    role = 2;
}

/* Read only after successful SDL_RenderPresent, never call the game renderer. */
void proofPresent(const uint32_t* rgba, unsigned w, unsigned h, unsigned pitch)
{
    if (!role) return;
    assert(((role == 1 || role == 2) && captured + 1 == role) ||
           (role == 3 && captured == 1 && !capturedDrop && replugSeat >= 0));
    assert(w == 400 && h == 240 && pitch >= w);
    static const char* tags[] = {NULL, "character-select", "original-e1-fight", "disconnected-roster"};
    char file[64];
    snprintf(file, sizeof(file), "%up-%s.ppm", wanted, tags[role]);
    FILE* f = fopen(file, "wbx");
    assert(f);
    fprintf(f, "P6\n%u %u\n255\n", w, h);
    unsigned nonzero = 0;
    for (unsigned y = 0; y < h; y++)
        for (unsigned x = 0; x < w; x++) {
            const uint32_t v = rgba[y*pitch + x];
            const unsigned char c[3] = {v & 255, (v >> 8) & 255, (v >> 16) & 255};
            nonzero += (c[0] | c[1] | c[2]) != 0;
            assert(fwrite(c, 1, sizeof(c), f) == sizeof(c));
        }
    assert(fclose(f) == 0 && nonzero > w*h/2);
    fprintf(proof, "presented original logical %ux%u %s, RGB nonblack pixels=%u\n", w, h, file, nonzero);
    if (role == 3) {
        capturedDrop = true;
        role = 0;
        return;
    }
    captured = role;
    role = 0;
    if (captured == 2) {
        assert(step == DONE && suiteMask == (wanted == PADS ? 4u : 2u) && cameraProof && joined == chosen);
        fprintf(proof, "PASS original native title -> Story -> character select -> authored E1 fight "
                "with %u SDL pads, %u distinct actors/HUDs and one shared camera.\n", wanted, wanted);
        /* End via the ordinary SDL event loop so game and saves close normally. */
        SDL_Event event = { .type = SDL_QUIT };
        assert(SDL_PushEvent(&event) == 1);
    }
}
