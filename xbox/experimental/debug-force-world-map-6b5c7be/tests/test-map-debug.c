#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "story.h"
#include "worldmap.h"
#include "save.h"

static max_align_t intro_storage;
static Ending *const intro = (Ending *)&intro_storage;
static Ending *owned_intro;
static unsigned intro_takes, intro_frees, map_calls;
static int map_result;

Ending* frontendTakeIntro(void)
{
    Ending *e = owned_intro;
    owned_intro = NULL;
    ++intro_takes;
    return e;
}
void endingDestroy(Ending* e)
{
    assert(e == intro || e == NULL);
    if (e)
        ++intro_frees;
}

int worldMapRun(C3D_RenderTarget* top, const FrontendChoice* choice, int justCompleted, int* stage)
{
    (void)top;
    ++map_calls;
    assert(!owned_intro);
    assert(justCompleted == 0 && *stage == 1);
    assert(choice->story && choice->storyNew);
    assert(!strcmp(choice->animProject, "test-hero") && choice->palette == 3);
    assert(!saveGet()->levelCount && !saveGet()->lastStagePlayed[0]);

    // Both writes are used in map-side code; neither can persist in a diagnostic build.
    assert(!saveWrite());
    saveWriteLater();
    assert(!saveWasWriting());
    // A user selecting any waypoint must not enter that stage.
    *stage = 2;
    return map_result;
}

int main(void)
{
    const SaveGame* s = saveGet();
    assert(!memcmp(s->magic, "TSAV", 4) && s->version == 4);
    assert(s->storyDifficulty == 1 && s->levelCount == 0 && s->heroCount == 0);
    assert(!s->lastStagePlayed[0]);

    for (int n = WORLDMAP_STAGE; n <= WORLDMAP_QUIT; ++n) {
        FrontendChoice choice = {.animProject = "test-hero", .palette = 3,
                                 .difficulty = 2, .story = true, .storyNew = true};
        owned_intro = n == WORLDMAP_STAGE ? intro : NULL;
        map_result = n;
        assert(!storyRun(NULL, &choice));
        assert(choice.exitGame && !owned_intro);
        assert(s == saveGet() && s->levelCount == 0 && !s->lastStagePlayed[0]);
        assert(s->storyDifficulty == 1);
    }
    assert(map_calls == 3 && intro_takes == 3 && intro_frees == 1);
    puts("PASS: actual diagnostic Story entry, all map returns, intro cleanup, map stage ignored, and writes disabled");
}
