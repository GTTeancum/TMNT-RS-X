#ifndef MARVEL_HEALTH_REGEN_H
#define MARVEL_HEALTH_REGEN_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <math.h>

typedef struct { float x, y; } MarvelRegenXY;

typedef enum {
    MARVEL_REGEN_UNBOUND,
    MARVEL_REGEN_WAITING,
    MARVEL_REGEN_PULSED,
    MARVEL_REGEN_COHORT_LOST
} MarvelRegenResult;

typedef enum {
    MARVEL_REGEN_END,
    MARVEL_REGEN_ENEMY,
    MARVEL_REGEN_UNAVAILABLE
} MarvelRegenStep;

typedef struct {
    void *stage_context;
    float (*read_clock)(void *emitter);
    void (*write_clock)(void *emitter, float seconds);
    int32_t (*hp)(void *actor);       /* Character.HP, not linked CurrentHP. */
    int32_t (*max_hp)(void *actor);
    int32_t (*amount)(void *emitter);
    float (*interval)(void *emitter);
    float (*radius)(void *emitter);
    void (*play_base_heal_fx)(void *emitter);
    void (*play_virtual_heal_fx)(void *recipient);
    void (*heal)(void *recipient, int32_t emitter_amount); /* virtual */

    /* Actual active scene's typed cache in registration order.
       Empty cohort = successful open then END. Stable during callbacks. */
    bool (*begin_enemies)(void *stage_context, void **cursor);
    MarvelRegenStep (*next_enemy)(void *cursor, void **actor);
    void (*end_enemies)(void *cursor);

    bool (*active)(void *actor);
    bool (*inside_pit)(void *actor);
    bool (*visible_on_screen)(void *actor);
    bool (*ko)(void *actor);
    bool (*dead)(void *actor);
    bool (*despawning)(void *actor);
    MarvelRegenXY (*emitter_xy)(void *actor);   /* Base Position2D. */
    MarvelRegenXY (*recipient_xy)(void *actor); /* Virtual Position2D. */
} MarvelHealthRegenOps;

static inline float marvel_regen_xy_distance(MarvelRegenXY a, MarvelRegenXY b)
{
    volatile float dx = a.x - b.x, dy = a.y - b.y;
    volatile float xx = dx * dx, yy = dy * dy;
    volatile float sum = xx + yy;
    return (float)sqrt((double)sum);
}

/* Only the existing Character status owner dispatches this after its
   CanUpdateStatusEffect check on an admitted live HealthRegen row. */
static inline MarvelRegenResult marvel_health_regen_update(
    const MarvelHealthRegenOps *o, void *emitter, float dt)
{
    if (!emitter || !o || !o->read_clock || !o->write_clock ||
        !o->hp || !o->max_hp || !o->amount || !o->interval ||
        !o->radius || !o->play_base_heal_fx || !o->play_virtual_heal_fx ||
        !o->heal || !o->begin_enemies || !o->next_enemy ||
        !o->end_enemies || !o->active || !o->inside_pit ||
        !o->visible_on_screen || !o->ko || !o->dead ||
        !o->despawning || !o->emitter_xy || !o->recipient_xy)
        return MARVEL_REGEN_UNBOUND;

    int32_t hp = o->hp(emitter);
    int32_t max_hp = o->max_hp(emitter);
    if (hp >= max_hp && !(o->radius(emitter) > 0.0f)) {
        o->write_clock(emitter, 0.0f);
        return MARVEL_REGEN_WAITING;
    }

    float clock = o->read_clock(emitter) + dt;
    o->write_clock(emitter, clock);
    clock = o->read_clock(emitter);
    if (!(clock >= o->interval(emitter)))
        return MARVEL_REGEN_WAITING;

    hp = o->hp(emitter);
    max_hp = o->max_hp(emitter);
    if (hp < max_hp) {
        o->play_base_heal_fx(emitter);
        o->heal(emitter, o->amount(emitter));
    }

    /* Reset to zero, without residual carry or catch-up. */
    o->write_clock(emitter, 0.0f);
    if (!(o->radius(emitter) > 0.0f))
        return MARVEL_REGEN_PULSED;

    void *cursor = NULL;
    if (!o->begin_enemies(o->stage_context, &cursor))
        return MARVEL_REGEN_COHORT_LOST;

    MarvelRegenResult result = MARVEL_REGEN_PULSED;
    for (;;) {
        void *enemy = NULL;
        MarvelRegenStep step = o->next_enemy(cursor, &enemy);
        if (step == MARVEL_REGEN_END)
            break;
        if (step != MARVEL_REGEN_ENEMY || !enemy) {
            result = MARVEL_REGEN_COHORT_LOST;
            break;
        }

        if (enemy == emitter || !o->active(enemy) || o->inside_pit(enemy) ||
            !o->visible_on_screen(enemy) || o->ko(enemy) || o->dead(enemy) ||
            o->despawning(enemy))
            continue;

        MarvelRegenXY source = o->emitter_xy(emitter);
        MarvelRegenXY target = o->recipient_xy(enemy);
        float distance = marvel_regen_xy_distance(source, target);
        if (!(distance <= o->radius(emitter)))
            continue;

        /* Full-HP recipients still receive the original FX call. */
        o->play_virtual_heal_fx(enemy);
        o->heal(enemy, o->amount(emitter));
    }

    o->end_enemies(cursor);
    return result;
}
#endif
