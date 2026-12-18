#include "bug_ko.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned count;
#define CHECK(c) do { ++count; if (!(c)) { \
    fprintf(stderr, "KO regression failed at line %d: %s\n", __LINE__, #c); \
    return EXIT_FAILURE; \
} } while (0)
#define HAS(reply, mask) (((reply).events & (mask)) == (mask))

static MarvelBugKoConfig config(void)
{
    /* Synthetic values so this contract can be tested without authored data. */
    return (MarvelBugKoConfig) {
        .horizontal_launch = 50, .horizontal_deceleration = 10, .vertical_launch = 80,
        .gravity_acceleration = 600, .gravity_max_speed = -900, .bounce_deceleration = 25,
        .fall_watchdog = 4.0f, .blink_duration = 0.5f, .blink_interval = 0.125f,
        .knockdown_on_ko = true, .allow_bounce = true
    };
}

static MarvelBugKoHit lethal(void)
{
    return (MarvelBugKoHit) {
        .hp_before = 12, .hp_after = 0, .damage_done = 12,
        .direction_x = 1.0f, .freeze_duration = 0.125f,
        .accepted = true, .authority = true
    };
}

int main(void)
{
    MarvelBugKo actor;
    MarvelBugKoConfig c = config();
    MarvelBugKoSample sample = {0};
    MarvelBugKoHit hit = lethal();
    CHECK(marvel_bug_ko_init(&actor, c));
    CHECK(marvel_bug_ko_body_active(&actor) && marvel_bug_ko_blocks_wave(&actor));
    hit.accepted = false;
    CHECK(!marvel_bug_ko_confirm_hit(&actor, hit).events);
    hit = lethal(); hit.authority = false;
    CHECK(!marvel_bug_ko_confirm_hit(&actor, hit).events);
    hit = lethal(); hit.hp_after = 1;
    CHECK(!marvel_bug_ko_confirm_hit(&actor, hit).events);
    hit = lethal(); hit.damage_done = 20;
    CHECK(!marvel_bug_ko_confirm_hit(&actor, hit).events);
    hit = lethal(); hit.direction_x = 0;
    CHECK(!marvel_bug_ko_confirm_hit(&actor, hit).events);

    MarvelBugKoReply r = marvel_bug_ko_confirm_hit(&actor, lethal());
    CHECK(HAS(r, MARVEL_BUG_KO_LETHAL_ACCEPTED | MARVEL_BUG_KO_PLAY_CLIP));
    CHECK(!HAS(r, MARVEL_BUG_KO_WAVE_UNBLOCKED) && actor.phase == MARVEL_BUG_KO_FALL);
    CHECK(r.clip == MARVEL_BUG_KO_CLIP_ASCENDING && r.freeze_duration == 0.125f);
    CHECK(marvel_bug_ko_blocks_wave(&actor));
    CHECK(!marvel_bug_ko_confirm_hit(&actor, lethal()).events);
    CHECK(!marvel_bug_ko_tick(&actor, NAN, sample).events);

    sample.frozen = true; sample.grounded = true;
    r = marvel_bug_ko_tick(&actor, 0.125f, sample);
    CHECK(r.events == MARVEL_BUG_KO_RELEASE_RING);
    CHECK(!marvel_bug_ko_tick(&actor, 0.125f, sample).events);
    CHECK(!actor.reaction_started && marvel_bug_ko_blocks_wave(&actor));
    sample.frozen = false;
    r = marvel_bug_ko_tick(&actor, 0.125f, sample);
    CHECK(r.events == MARVEL_BUG_KO_MOTION && actor.reaction_started);
    CHECK(r.velocity.x == 50 && r.velocity.y == 0 && r.velocity.z == 80);
    CHECK(r.acceleration.x == 10 && r.acceleration.y == 0 && r.acceleration.z == 600);
    CHECK(r.target_velocity.x == 0 && r.target_velocity.z == -900);

    sample.grounded = false; sample.world_z = 8; sample.velocity_z = 3;
    sample.target_velocity_z = -900;
    CHECK(!marvel_bug_ko_tick(&actor, 0.125f, sample).events);
    sample.velocity_z = 0;
    r = marvel_bug_ko_tick(&actor, 0.125f, sample);
    CHECK(r.events == MARVEL_BUG_KO_PLAY_CLIP && r.clip == MARVEL_BUG_KO_CLIP_DESCENDING);
    sample.grounded = true; sample.world_z = 0; sample.frozen = true;
    CHECK(!marvel_bug_ko_tick(&actor, 0.125f, sample).events);
    CHECK(marvel_bug_ko_blocks_wave(&actor));
    sample.frozen = false;
    r = marvel_bug_ko_tick(&actor, 0.125f, sample);
    CHECK(HAS(r, MARVEL_BUG_KO_MOTION | MARVEL_BUG_KO_PLAY_CLIP | MARVEL_BUG_KO_BOUNCED));
    CHECK(r.clip == MARVEL_BUG_KO_CLIP_BOUNCE && r.velocity.z == 0 && actor.bounced);
    CHECK(marvel_bug_ko_blocks_wave(&actor));
    CHECK(!marvel_bug_ko_tick(&actor, 0.125f, sample).events);
    CHECK(marvel_bug_ko_blocks_wave(&actor));
    /* Downbounce need not finish. State13 needs a real ground poll. */
    sample.animator_clip = MARVEL_BUG_KO_CLIP_BOUNCE;
    r = marvel_bug_ko_tick(&actor, 0.125f, sample);
    CHECK(HAS(r, MARVEL_BUG_KO_ENTER_DOWN | MARVEL_BUG_KO_WAVE_UNBLOCKED | MARVEL_BUG_KO_PLAY_CLIP));
    CHECK(r.clip == MARVEL_BUG_KO_CLIP_DOWN && !marvel_bug_ko_blocks_wave(&actor));
    CHECK(marvel_bug_ko_body_active(&actor) && actor.visible);
    sample.animator_finished = true; /* Stale event from previous clip. */
    CHECK(!marvel_bug_ko_tick(&actor, 0.125f, sample).events);
    CHECK(!actor.blinking && marvel_bug_ko_body_active(&actor));
    sample.animator_clip = MARVEL_BUG_KO_CLIP_DOWN;
    sample.animator_finished = false;
    CHECK(!marvel_bug_ko_tick(&actor, 0.125f, sample).events);
    sample.animator_finished = true;
    r = marvel_bug_ko_tick(&actor, 0.5f, sample);
    CHECK(HAS(r, MARVEL_BUG_KO_BEGIN_BLINK) && !HAS(r, MARVEL_BUG_KO_DESPAWN));
    CHECK(marvel_bug_ko_body_active(&actor)); /* Strictly greater than, not equal. */
    r = marvel_bug_ko_tick(&actor, 0.125f, sample);
    CHECK(HAS(r, MARVEL_BUG_KO_DESPAWN) && !HAS(r, MARVEL_BUG_KO_WAVE_UNBLOCKED));
    CHECK(!r.visible && !marvel_bug_ko_body_active(&actor));
    CHECK(!marvel_bug_ko_tick(&actor, 0.125f, sample).events);
    CHECK(!marvel_bug_ko_confirm_hit(&actor, lethal()).events);

    c = config(); c.knockdown_on_ko = false;
    CHECK(marvel_bug_ko_init(&actor, c));
    r = marvel_bug_ko_confirm_hit(&actor, lethal());
    CHECK(HAS(r, MARVEL_BUG_KO_LETHAL_ACCEPTED | MARVEL_BUG_KO_ENTER_DOWN | MARVEL_BUG_KO_WAVE_UNBLOCKED));
    CHECK(r.freeze_duration == 0.0f && marvel_bug_ko_body_active(&actor));
    sample.animator_finished = false;
    CHECK(marvel_bug_ko_tick(&actor, 0.125f, sample).events == MARVEL_BUG_KO_RELEASE_RING);

    c = config(); c.allow_bounce = false; c.fall_watchdog = 0.25f;
    CHECK(marvel_bug_ko_init(&actor, c));
    CHECK(HAS(marvel_bug_ko_confirm_hit(&actor, lethal()), MARVEL_BUG_KO_LETHAL_ACCEPTED));
    sample = (MarvelBugKoSample){.world_z=12, .floor_z=0, .velocity_z=15, .target_velocity_z=-900};
    CHECK(HAS(marvel_bug_ko_tick(&actor, 0.125f, sample), MARVEL_BUG_KO_MOTION));
    r = marvel_bug_ko_tick(&actor, 0.25f, sample);
    CHECK(HAS(r, MARVEL_BUG_KO_DESPAWN | MARVEL_BUG_KO_FALL_WATCHDOG | MARVEL_BUG_KO_WAVE_UNBLOCKED));
    CHECK(!HAS(r, MARVEL_BUG_KO_ENTER_DOWN) && !marvel_bug_ko_blocks_wave(&actor));

    c = config(); c.allow_bounce = false;
    CHECK(marvel_bug_ko_init(&actor, c));
    CHECK(HAS(marvel_bug_ko_confirm_hit(&actor, lethal()), MARVEL_BUG_KO_LETHAL_ACCEPTED));
    sample = (MarvelBugKoSample){.world_z=10, .floor_z=10, .velocity_z=0, .target_velocity_z=-900};
    CHECK(HAS(marvel_bug_ko_tick(&actor, 0.125f, sample), MARVEL_BUG_KO_MOTION));
    CHECK(!HAS(marvel_bug_ko_tick(&actor, 0.125f, sample), MARVEL_BUG_KO_ENTER_DOWN));
    sample.target_velocity_z = 0; /* Explicit stationary-floor alternate. */
    CHECK(HAS(marvel_bug_ko_tick(&actor, 0.125f, sample), MARVEL_BUG_KO_ENTER_DOWN));
    sample.animator_clip = MARVEL_BUG_KO_CLIP_DOWN;
    sample.animator_finished = true;
    CHECK(HAS(marvel_bug_ko_tick(&actor, 0.125f, sample), MARVEL_BUG_KO_BEGIN_BLINK));
    r = marvel_bug_ko_tick(&actor, 0.125f, sample);
    CHECK(HAS(r, MARVEL_BUG_KO_VISIBILITY) && !r.visible);
    r = marvel_bug_ko_tick(&actor, 0.125f, sample);
    CHECK(HAS(r, MARVEL_BUG_KO_VISIBILITY) && r.visible);

    c = config(); c.blink_interval = 0;
    CHECK(!marvel_bug_ko_init(&actor, c));
    c = config(); c.gravity_max_speed = 0;
    CHECK(!marvel_bug_ko_init(&actor, c));

    printf("PASS: %u Bug KO scheduler and lease assertions.\n", count);
    return EXIT_SUCCESS;
}
