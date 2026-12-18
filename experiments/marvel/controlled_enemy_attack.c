/*
 * Source-bounded enemy attack execution after a selected Attack1 and a
 * grantable attack slot/token. Control of enemy movement, RNG selection,
 * arbitration side effects and defenses are explicitly outside this fixture.
 * Compile this standalone fixture TU, without separate component objects.
 */
#include "enemy_combat_gate.c"
#include "combat_overlap.c"
#include "animation_step.c"
#include "single_hit.c"

enum { CONTROLLED_MAX_ENEMY_FRAMES = 32 };

typedef struct MarvelControlledEnemy {
    size_t frame, count;
    float delay, effective_damage;
    uint32_t attack_id;
    bool attacking;
} MarvelControlledEnemy;

typedef struct MarvelEnemyAttackWitness {
    size_t frame;
    int32_t damage, target_hp;
    bool overlapping, duplicate, finished;
} MarvelEnemyAttackWitness;

bool marvel_controlled_enemy_begin(MarvelControlledEnemy *s, MarvelEnemyGate gate,
        const float *durations, size_t count, uint32_t attack_id, float effective_damage)
{
    if (!s || s->attacking || !durations || !count || count > CONTROLLED_MAX_ENEMY_FRAMES ||
        !attack_id || !isfinite(effective_damage) || effective_damage < 0.0f ||
        (double)effective_damage > INT32_MAX ||
        marvel_ordinary_enemy_gate(gate) != MARVEL_ENEMY_ORDINARY_ALLOWED)
        return false;
    for (size_t i = 0; i < count; ++i)
        if (!isfinite(durations[i]) || durations[i] <= 0.0f)
            return false;
    *s = (MarvelControlledEnemy){0,count,durations[0],effective_damage,attack_id,true};
    return true;
}

/* The supplied array contains transformed candidates; zero mask is a
 * non-attacking frame. All boxes and target position are caller-owned. */
bool marvel_controlled_enemy_tick(MarvelControlledEnemy *s, const float *durations,
        const MarvelCombatBox *attack_boxes, MarvelCombatBox target,
        MarvelHitVictim *victim, float dt, MarvelEnemyAttackWitness *w)
{
    if (!s || !s->attacking || !durations || !attack_boxes || !victim || !w ||
        s->frame >= s->count || !isfinite(dt) || dt < 0.0f)
        return false;
    *w = (MarvelEnemyAttackWitness){0};
    w->frame = s->frame;
    w->overlapping = marvel_combat_overlap(attack_boxes[s->frame], target, true);
    if (w->overlapping) {
        enum MarvelHitStatus h = marvel_accept_single_hit(victim, s->attack_id,
            s->effective_damage, &w->damage);
        if (h == MARVEL_HIT_INVALID)
            return false;
        w->duplicate = h == MARVEL_HIT_DUPLICATE;
    }
    w->target_hp = victim->hp;
    enum MarvelFrameStep step = marvel_step_forward(durations, s->count,
        &s->frame, &s->delay, dt, 1.0f);
    if (step == MARVEL_FRAME_INVALID)
        return false;
    if (step == MARVEL_FRAME_END) {
        w->finished = true;
        s->attacking = false;
    }
    return true;
}
