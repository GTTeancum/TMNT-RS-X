/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Included from the real Story game loop, after the optional co-op source. */
#include <tmnx-frame-trace.h>
/* One counter per real Story loop iteration, including skipped draws. */
static uint32_t traceStoryIteration;
_Static_assert(offsetof(CamBlock,obj) == 0, "authored camera block embeds its SceneObject");

static void traceStoryWave(TmnxFrameTraceContext* c, const Scene* scene)
{
    c->arenaId = c->waveIndex = UINT16_MAX;
    c->waveState = c->waveContent = UINT8_MAX;
    /* Existing collision candidates include breakables. This is not an
       enemy population, and can defer invalidations until the next pass. */
    c->collisionTargets = scene->enemyCount >= 0 && scene->enemyCount < UINT16_MAX
                        ? (uint16_t)scene->enemyCount : UINT16_MAX;
    const SceneObject* active = scene->currentCameraBlock;
    if (!active) return;
    c->flags |= TMNX_FT_CAMERA_BLOCK;

    /* camBlockInit receives &Level.blocks[authored object data index].
       Use that verified array slot, not the mutable SceneObject.index or
       an address leaked into the trace. Ignore non-authored owners. */
    if (active->kind != OBJ_CAMBLOCK || !gLevel.blocks || !gLevel.lh) return;
    const uintptr_t ptr = (uintptr_t)active, base = (uintptr_t)gLevel.blocks;
    if (ptr < base) return;
    const uintptr_t distance = ptr - base;
    const uintptr_t idx = distance / sizeof(CamBlock);
    if (distance % sizeof(CamBlock) || idx >= gLevel.lh->camBlockCount || idx >= UINT16_MAX) return;

    const CamBlock* block = &gLevel.blocks[idx];
    if (&block->obj != active || !block->data) return;
    c->arenaId = (uint16_t)idx;
    c->waveState = block->state;
    if (block->contentCount >= 0 && block->contentCount <= CAMBLOCK_MAX_CONTENT)
        c->waveContent = (uint8_t)block->contentCount;
    const int activeWave = block->data->introWave >= 0 && !block->hasPlayedIntroWave
                         ? block->data->introWave : block->currentWaveIndex;
    if (activeWave >= 0 && activeWave < block->data->waveCount && activeWave < UINT16_MAX)
        c->waveIndex = (uint16_t)activeWave;
}


static uint16_t traceRoom(const Scene* scene)
{
    /* At both call sites scene is the currently assigned gScenes element,
       never an arbitrary or staged resource pointer. Room 1 is element 0. */
    return (uint16_t)(scene - gScenes + 1);
}

static void traceStoryHero(TmnxFrameTraceContext* c, const Player* hero,
                          unsigned authoredId, unsigned seat)
{
    if (!hero || !hero->c.obj.active) return;
    c->activeHeroIds |= (uint8_t)(1u << authoredId);
    ++c->activeHeroCount;
    if (seat < 4) c->activeHeroSeats |= (uint8_t)(1u << seat);
    if (playerHasControl(hero)) c->controlHeroIds |= (uint8_t)(1u << authoredId);
}

static TmnxFrameTraceContext traceStoryContext(const Scene* scene, const Player* solo,
                                             const TmnxFrameTraceUpdate* update,
                                             bool ticked, bool halted, bool contextSkip, int hudState)
{
    TmnxFrameTraceContext c = {0};
    c.stage = scene->stageNumber > 0 && scene->stageNumber <= UINT16_MAX
            ? (uint16_t)scene->stageNumber : 0;
    c.room = traceRoom(scene);
    c.hudState = hudState >= 0 && hudState < UINT8_MAX ? (uint8_t)hudState : UINT8_MAX;
    c.attachedPadSeats = tmnxFrameTraceAttachedPads();
    traceStoryWave(&c, scene);
    if (update->loadedThisIteration) c.flags |= TMNX_FT_LOAD_AT_LOOP_BEGIN;
    if (scene->cameraInCutscene || scene->hudCutsceneActive || gEnding) c.flags |= TMNX_FT_CUTSCENE;
    if (ticked && scene->frozeThisFrame) c.flags |= TMNX_FT_SCENE_FREEZE;
    if (contextSkip) c.flags |= TMNX_FT_CONTEXT_SKIP;
    if (update->room != c.room) c.flags |= TMNX_FT_ROOM_CHANGED;
    if (audioCurrentMusic()[0]) c.flags |= TMNX_FT_SONG_NAMED;
    if (ticked) c.flags |= TMNX_FT_REAL_SCENE_TICK;
    if (ticked && !halted && !contextSkip && hudState == 0 &&
        !(c.flags & (TMNX_FT_CUTSCENE | TMNX_FT_SCENE_FREEZE | TMNX_FT_ROOM_CHANGED |
                     TMNX_FT_LOAD_AT_LOOP_BEGIN)))
        c.flags |= TMNX_FT_STEADY_PLAY;

#ifdef TMNX_LOCAL_COOP
    if (coopActive()) {
        /* Roster IDs are dense but seats need not be. Only the real scene
           membership + active flag can promote a hero into the active masks. */
        for (unsigned id = 0; id < gCoop.party.count && id < TMNX_LOCAL_SEATS && id < 4; ++id) {
            const unsigned seat = gCoop.party.member[id].seat;
            if (seat < 4) c.rosterSeats |= (uint8_t)(1u << seat);
            traceStoryHero(&c, scenePlayerById(scene, (int)id), id, seat);
        }
        return c;
    }
#endif
    c.rosterSeats = 1;
    for (int i = 0; i < scene->playerCount && i < SCENE_MAX_PLAYERS; ++i) {
        if (scene->players[i] == solo) {
            traceStoryHero(&c, solo, 0, 0);
            break;
        }
    }
    return c;
}
