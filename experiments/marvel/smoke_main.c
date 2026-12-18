#include <hal/debug.h>
#include <hal/video.h>
#include <windows.h>
int marvel_smoke_first_bug_sequence(void);
int marvel_smoke_wave_rules(void);
int marvel_smoke_wave_clock(void);
int marvel_smoke_story_result(void);
int marvel_smoke_combat_overlap(void);
int marvel_smoke_animation_step(void);
int marvel_smoke_single_hit(void);
int marvel_smoke_team_swap(void);
int marvel_smoke_ground_walk(void);
int marvel_smoke_enemy_combat_gate(void);
int marvel_smoke_enemy_range(void);
int marvel_smoke_enemy_seek(void);
struct check { const char *name; int (*run)(void); };
int main(void)
{
    static const struct check checks[] = {
#ifdef MARVEL_SMOKE_FIRST_BUG
        {"one controlled Bug sequence", marvel_smoke_first_bug_sequence}
#else
        {"wave selection/reset", marvel_smoke_wave_rules},
        {"wave timers", marvel_smoke_wave_clock},
        {"story result", marvel_smoke_story_result},
        {"combat overlap", marvel_smoke_combat_overlap},
        {"attack clock", marvel_smoke_animation_step},
        {"single hit", marvel_smoke_single_hit},
        {"grounded team swap", marvel_smoke_team_swap},
        {"neutral ground walk", marvel_smoke_ground_walk},
        {"enemy dispatch and hurt clock", marvel_smoke_enemy_combat_gate},
        {"enemy range and slot gate", marvel_smoke_enemy_range},
        {"enemy seek and braking", marvel_smoke_enemy_seek}
#endif
    };
    unsigned count = sizeof checks / sizeof checks[0];
    unsigned failed = 0;
    XVideoSetMode(640, 480, 32, REFRESH_DEFAULT);
    debugPrint("Marvel recovery: synthetic Xbox smoke\n");
    for (unsigned i = 0; i < count; ++i) {
        int result = checks[i].run();
        failed += (result != 0);
        debugPrint("%s: %s\n", checks[i].name, result ? "FAIL" : "PASS");
    }
    debugPrint("MARVEL_SMOKE_%s (%u/%u passed)\n",
        failed ? "FAIL" : "PASS", count - failed, count);
    for (;;) Sleep(250);
}
