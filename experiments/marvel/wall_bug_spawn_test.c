#include "wall_bug_spawn.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned checks;

#define CHECK(x) do { \
    ++checks; \
    if (!(x)) { fprintf(stderr, "wall_bug_spawn_test:%d: %s\n", __LINE__, #x); return EXIT_FAILURE; } \
} while (0)

static bool near(float a, float b) { return fabsf(a - b) <= 0.02f; }

int main(void)
{
    /* Inspectable authored initial pose/angle; physics observations below
     * are synthetic boundary inputs, not a supposed retail landing trace. */
    const MarvelWallBugConfig authored = {
        {712,736,140}, 35,35,150, -100,200,20, false,true
    };
    MarvelWallBug left, right;
    CHECK(!marvel_wall_bug_init(0, &authored));
    CHECK(marvel_wall_bug_init(&left, &authored));
    CHECK(left.position.z == 140.0f);
    CHECK(marvel_wall_bug_camera_wave_start(&left) == 0);
    CHECK((marvel_wall_bug_prepare(&left) & MARVEL_WALL_EVENT_SPAWN_WALL) != 0);
    CHECK(left.phase == MARVEL_WALL_BUG_WAIT_CAMERA && left.clip == MARVEL_WALL_CLIP_SPAWN_WALL);
    CHECK(marvel_wall_bug_prepare(&left) == 0);
    CHECK(marvel_wall_bug_land_tick(&left, true) == 0);
    CHECK((marvel_wall_bug_camera_wave_start(&left) & (MARVEL_WALL_EVENT_LAUNCH |
           MARVEL_WALL_EVENT_SPAWN_FALL)) == (MARVEL_WALL_EVENT_LAUNCH | MARVEL_WALL_EVENT_SPAWN_FALL));
    CHECK(marvel_wall_bug_camera_wave_start(&left) == 0);
    CHECK(left.phase == MARVEL_WALL_BUG_AIRBORNE && left.clip == MARVEL_WALL_CLIP_JUMP_UP);
    CHECK(near(left.velocity.x, -100.65f) && near(left.velocity.y, 70.48f) && near(left.velocity.z, 86.04f));
    CHECK(left.max_speed.x == left.velocity.x && left.max_speed.y == left.velocity.y && left.max_speed.z == 200.0f);
    CHECK(left.acceleration.z == -100 && !left.use_playfield_passive_speed);

    MarvelWallBugPhysicsSample p = {{701,740,120},{-10,3,-1},false,true,false};
    CHECK(marvel_wall_bug_after_collision(&left, p) == 0 && left.wait_for_collision_update);
    p.displacement_enabled = true;
    CHECK(marvel_wall_bug_after_collision(&left, p) == 0 && !left.wait_for_collision_update);
    p.grounded = false;
    p.position.z = 0;
    CHECK(marvel_wall_bug_after_collision(&left, p) == 0);
    p.grounded = true;
    p.velocity.z = 0.1f;
    CHECK((marvel_wall_bug_after_collision(&left, p) & MARVEL_WALL_EVENT_LANDED) == 0);
    CHECK(left.clip == MARVEL_WALL_CLIP_JUMP_APEX);
    CHECK(marvel_wall_bug_after_collision(&left, p) == MARVEL_WALL_EVENT_CLIP_CHANGED);
    CHECK(left.clip == MARVEL_WALL_CLIP_JUMP_UP);
    CHECK(marvel_wall_bug_after_collision(&left, p) == MARVEL_WALL_EVENT_CLIP_CHANGED);
    CHECK(left.clip == MARVEL_WALL_CLIP_JUMP_APEX);
    p.current_animation_finished = true;
    p.velocity.z = 0;
    p.grounded = false;
    CHECK(marvel_wall_bug_after_collision(&left, p) == MARVEL_WALL_EVENT_CLIP_CHANGED);
    CHECK(left.clip == MARVEL_WALL_CLIP_JUMP_DOWN);
    p.grounded = true;
    p.position = (MarvelWallVec){660,760,12};
    CHECK((marvel_wall_bug_after_collision(&left, p) & MARVEL_WALL_EVENT_LANDED) != 0);
    CHECK(left.position.x == 660 && left.position.y == 760 && left.position.z == 12);
    CHECK(left.phase == MARVEL_WALL_BUG_LANDING && left.clip == MARVEL_WALL_CLIP_LAND);
    CHECK(left.velocity.x == 0 && left.velocity.y == 0 && left.velocity.z == 0 && left.acceleration.z == 0 && left.max_speed.z == 0);
    CHECK(marvel_wall_bug_land_tick(&left, false) == 0);
    CHECK(marvel_wall_bug_land_tick(&left, true) == MARVEL_WALL_EVENT_ENTER_COMBAT);
    CHECK(left.acceleration.z == -100 && left.max_speed.z == 200);
    CHECK(marvel_wall_bug_land_tick(&left, true) == 0);

    MarvelWallBugConfig mirror = authored;
    mirror.facing_right = true;
    mirror.has_land_animation = false;
    CHECK(marvel_wall_bug_init(&right, &mirror));
    CHECK(marvel_wall_bug_prepare(&right) != 0);
    CHECK(marvel_wall_bug_camera_wave_start(&right) != 0);
    CHECK(near(right.velocity.x, 100.65f) && near(right.velocity.y, 70.48f) && near(right.velocity.z, 86.04f));
    CHECK(!marvel_wall_bug_post_tick_rescue(&right, 140.0f));
    CHECK((marvel_wall_bug_post_tick_rescue(&right, 141.0f) & MARVEL_WALL_EVENT_RESCUED) != 0);
    CHECK(right.position.z == 141.0f && right.position.x == 712.0f);
    CHECK(marvel_wall_bug_land_tick(&right, false) == MARVEL_WALL_EVENT_ENTER_COMBAT);
    printf("%u wall Bug boundary checks passed (host; synthetic collision observations)\n", checks);
    return EXIT_SUCCESS;
}
