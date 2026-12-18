#include "bug_ko.h"
#include <math.h>

static bool nonnegative(float x) { return isfinite(x) && x >= 0.0f; }
static bool positive(float x) { return isfinite(x) && x > 0.0f; }

bool marvel_bug_ko_init(MarvelBugKo *bug, MarvelBugKoConfig config)
{
    if (!bug || !nonnegative(config.horizontal_launch) ||
        !nonnegative(config.horizontal_deceleration) || !positive(config.vertical_launch) ||
        !positive(config.gravity_acceleration) || !isfinite(config.gravity_max_speed) ||
        config.gravity_max_speed >= 0.0f || !nonnegative(config.bounce_deceleration) ||
        !positive(config.fall_watchdog) || !nonnegative(config.blink_duration) ||
        !positive(config.blink_interval))
        return false;
    *bug = (MarvelBugKo){
        .config = config, .phase = MARVEL_BUG_KO_LIVE, .wave_lease = true, .visible = true
    };
    return true;
}

bool marvel_bug_ko_body_active(const MarvelBugKo *bug)
{
    return bug && bug->phase != MARVEL_BUG_KO_INACTIVE;
}

bool marvel_bug_ko_blocks_wave(const MarvelBugKo *bug)
{
    return marvel_bug_ko_body_active(bug) && bug->wave_lease;
}

static MarvelBugKoReply reply_for(const MarvelBugKo *bug)
{
    return (MarvelBugKoReply) {
        .clip = bug ? bug->clip : MARVEL_BUG_KO_CLIP_NONE,
        .visible = bug && bug->visible
    };
}

static void play(MarvelBugKo *bug, MarvelBugKoReply *reply, MarvelBugKoClip clip)
{
    if (bug->clip == clip) return;
    bug->clip = clip;
    reply->clip = clip;
    reply->events |= MARVEL_BUG_KO_PLAY_CLIP;
}

static void show(MarvelBugKo *bug, MarvelBugKoReply *reply, bool visible)
{
    if (bug->visible == visible) return;
    bug->visible = visible;
    reply->visible = visible;
    reply->events |= MARVEL_BUG_KO_VISIBILITY;
}

static void enter_down(MarvelBugKo *bug, MarvelBugKoReply *reply)
{
    if (marvel_bug_ko_blocks_wave(bug)) reply->events |= MARVEL_BUG_KO_WAVE_UNBLOCKED;
    bug->wave_lease = false;
    bug->phase = MARVEL_BUG_KO_DOWN;
    bug->blink_elapsed = 0.0f;
    bug->blinking = false;
    reply->events |= MARVEL_BUG_KO_ENTER_DOWN;
    play(bug, reply, MARVEL_BUG_KO_CLIP_DOWN);
}

static void despawn(MarvelBugKo *bug, MarvelBugKoReply *reply)
{
    if (marvel_bug_ko_blocks_wave(bug)) reply->events |= MARVEL_BUG_KO_WAVE_UNBLOCKED;
    bug->phase = MARVEL_BUG_KO_INACTIVE;
    show(bug, reply, false);
    reply->events |= MARVEL_BUG_KO_DESPAWN;
}

MarvelBugKoReply marvel_bug_ko_confirm_hit(MarvelBugKo *bug, MarvelBugKoHit hit)
{
    MarvelBugKoReply reply = reply_for(bug);
    if (!bug || bug->phase != MARVEL_BUG_KO_LIVE || !hit.authority || !hit.accepted ||
        !hit.hp_before || hit.hp_after != 0 || hit.damage_done != hit.hp_before ||
        !isfinite(hit.direction_x) || !isfinite(hit.direction_y) ||
        !nonnegative(hit.freeze_duration))
        return reply;
    const float len2 = hit.direction_x * hit.direction_x + hit.direction_y * hit.direction_y;
    if (bug->config.knockdown_on_ko && !(len2 >= 0.995f && len2 <= 1.005f))
        return reply;
    reply.events |= MARVEL_BUG_KO_LETHAL_ACCEPTED;
    bug->ring_release_pending = true;
    if (!bug->config.knockdown_on_ko) {
        enter_down(bug, &reply);
        return reply;
    }
    bug->phase = MARVEL_BUG_KO_FALL;
    bug->direction_x = hit.direction_x;
    bug->direction_y = hit.direction_y;
    bug->fall_remaining = bug->config.fall_watchdog;
    bug->waiting_collision = true;
    reply.freeze_duration = hit.freeze_duration;
    play(bug, &reply, MARVEL_BUG_KO_CLIP_ASCENDING);
    return reply;
}

static void launch(MarvelBugKo *bug, MarvelBugKoReply *reply)
{
    const MarvelBugKoConfig *config = &bug->config;
    reply->velocity = (MarvelBugKoVec){
        bug->direction_x * config->horizontal_launch,
        bug->direction_y * config->horizontal_launch,
        config->vertical_launch
    };
    reply->acceleration = (MarvelBugKoVec){
        fabsf(bug->direction_x) * config->horizontal_deceleration,
        fabsf(bug->direction_y) * config->horizontal_deceleration,
        config->gravity_acceleration
    };
    reply->target_velocity = (MarvelBugKoVec){
        config->horizontal_deceleration == 0.0f ? reply->velocity.x : 0.0f,
        config->horizontal_deceleration == 0.0f ? reply->velocity.y : 0.0f,
        config->gravity_max_speed
    };
    reply->events |= MARVEL_BUG_KO_MOTION;
}

static void bounce(MarvelBugKo *bug, MarvelBugKoReply *reply)
{
    /* Fresh normal damage has zero bounce factor. The configured KO fall
     * preset contributes the launch impulses, not its separate bounce factor. */
    reply->velocity = (MarvelBugKoVec){0.0f, 0.0f, 0.0f};
    reply->acceleration = (MarvelBugKoVec){
        bug->config.bounce_deceleration, 0.0f, bug->config.gravity_acceleration
    };
    reply->target_velocity = (MarvelBugKoVec){0.0f, 0.0f, bug->config.gravity_max_speed};
    reply->events |= MARVEL_BUG_KO_MOTION | MARVEL_BUG_KO_BOUNCED;
    bug->bounced = true;
    bug->waiting_collision = true;
    play(bug, reply, MARVEL_BUG_KO_CLIP_BOUNCE);
}

MarvelBugKoReply marvel_bug_ko_tick(MarvelBugKo *bug, float dt, MarvelBugKoSample sample)
{
    MarvelBugKoReply reply = reply_for(bug);
    if (!bug || (bug->phase != MARVEL_BUG_KO_FALL && bug->phase != MARVEL_BUG_KO_DOWN) ||
        !positive(dt))
        return reply;
    if (bug->phase == MARVEL_BUG_KO_FALL &&
        (!isfinite(sample.world_z) || !isfinite(sample.floor_z) ||
         !isfinite(sample.velocity_z) || !isfinite(sample.target_velocity_z)))
        return reply;
    if (bug->ring_release_pending) {
        bug->ring_release_pending = false;
        reply.events |= MARVEL_BUG_KO_RELEASE_RING;
    }
    if (bug->phase == MARVEL_BUG_KO_DOWN) {
        if (!bug->blinking) {
            if (sample.animator_clip != MARVEL_BUG_KO_CLIP_DOWN || !sample.animator_finished)
                return reply;
            bug->blinking = true;
            reply.events |= MARVEL_BUG_KO_BEGIN_BLINK;
        }
        const double interval = bug->config.blink_interval;
        show(bug, &reply, fmod(bug->blink_elapsed, 2.0 * interval) < interval);
        bug->blink_elapsed += dt;
        if (bug->blink_elapsed > bug->config.blink_duration) despawn(bug, &reply);
        return reply;
    }

    if (!bug->reaction_started) {
        if (sample.frozen || sample.reaction_paused) return reply;
        launch(bug, &reply);
        bug->reaction_started = true;
    }
    if (bug->waiting_collision) {
        bug->waiting_collision = false;
        return reply;
    }

    const bool at_stationary_floor = !sample.reaction_paused &&
        sample.target_velocity_z == 0.0f && sample.world_z == sample.floor_z;
    if (!sample.frozen && (sample.grounded || at_stationary_floor)) {
        if (bug->config.allow_bounce && !bug->bounced) {
            bounce(bug, &reply);
        } else {
            enter_down(bug, &reply);
            return reply;
        }
    } else if (!bug->bounced && sample.velocity_z <= 0.0f &&
               bug->clip == MARVEL_BUG_KO_CLIP_ASCENDING) {
        play(bug, &reply, MARVEL_BUG_KO_CLIP_DESCENDING);
    }

    bug->fall_remaining -= dt;
    if (bug->fall_remaining <= 0.0f) {
        reply.events |= MARVEL_BUG_KO_FALL_WATCHDOG;
        despawn(bug, &reply);
    }
    return reply;
}
