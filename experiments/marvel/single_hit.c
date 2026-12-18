/*
 * Marvel first ordinary melee fixture: accepted-hit bookkeeping.
 * Upstream resolves overlap, cancellation/eligibility, and defenses.
 * Pass already computed effective damage, not authored base damage unless
 * the fixture has explicitly selected the neutral modifier path.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <math.h>

enum MarvelHitStatus {
    MARVEL_HIT_INVALID = -1,
    MARVEL_HIT_DUPLICATE,
    MARVEL_HIT_NO_HP_CHANGE,
    MARVEL_HIT_HURT
};

typedef struct MarvelHitVictim {
    int32_t hp;
    bool invulnerable;
    bool can_be_hurt;
    uint32_t *ids;
    size_t used;
    size_t capacity;
} MarvelHitVictim;

enum MarvelHitStatus marvel_accept_single_hit(MarvelHitVictim *v,
        uint32_t attack_id, float effective_damage, int32_t *damage_done)
{
    if (!damage_done)
        return MARVEL_HIT_INVALID;
    *damage_done = 0;
    if (!v || !v->ids || v->used > v->capacity || !attack_id || v->hp < 0 ||
        !isfinite(effective_damage) || effective_damage < 0.0f ||
        (double)effective_damage > INT32_MAX)
        return MARVEL_HIT_INVALID;
    for (size_t i = 0; i < v->used; ++i)
        if (v->ids[i] == attack_id)
            return MARVEL_HIT_DUPLICATE;
    if (v->used == v->capacity)
        return MARVEL_HIT_INVALID;

    /* Registration precedes DamageTaker.Hurt for this accepted path.
     * Hurt invulnerability here is not an upstream ignore/defense gate. */
    v->ids[v->used++] = attack_id;
    if (v->invulnerable || !v->can_be_hurt)
        return MARVEL_HIT_NO_HP_CHANGE;

    int32_t damage = (int32_t)effective_damage;
    if (damage > v->hp)
        damage = v->hp;
    v->hp -= damage;
    *damage_done = damage;
    return damage ? MARVEL_HIT_HURT : MARVEL_HIT_NO_HP_CHANGE;
}

#ifdef MARVEL_SINGLE_HIT_TEST
#include <stdio.h>
#include <stdlib.h>
static unsigned checks;
#define CHECK(x) do { \
    ++checks; \
    if (!(x)) { fprintf(stderr, "Hit check failed at line %d\n", __LINE__); return EXIT_FAILURE; } \
} while (0)
int main(void)
{
    uint32_t first[5] = {0}, second[1] = {0};
    MarvelHitVictim a = {100, false, true, first, 0, 5};
    MarvelHitVictim b = {12, false, true, second, 0, 1};
    int32_t damage;

    CHECK(marvel_accept_single_hit(&a, 1, 20.9f, &damage) == MARVEL_HIT_HURT);
    CHECK(a.hp == 80 && damage == 20 && a.used == 1);
    CHECK(marvel_accept_single_hit(&a, 1, 20.9f, &damage) == MARVEL_HIT_DUPLICATE);
    CHECK(a.hp == 80 && damage == 0 && a.used == 1);
    CHECK(marvel_accept_single_hit(&b, 1, 20.9f, &damage) == MARVEL_HIT_HURT);
    CHECK(b.hp == 0 && damage == 12);
    CHECK(marvel_accept_single_hit(&b, 2, 20.9f, &damage) == MARVEL_HIT_INVALID);
    CHECK(b.used == 1 && damage == 0);

    a.invulnerable = true;
    CHECK(marvel_accept_single_hit(&a, 2, 20.0f, &damage) == MARVEL_HIT_NO_HP_CHANGE);
    CHECK(a.hp == 80 && a.used == 2 && damage == 0);
    a.invulnerable = false;
    CHECK(marvel_accept_single_hit(&a, 2, 20.0f, &damage) == MARVEL_HIT_DUPLICATE);
    CHECK(marvel_accept_single_hit(&a, 3, 20.0f, &damage) == MARVEL_HIT_HURT);
    CHECK(a.hp == 60 && damage == 20);
    a.can_be_hurt = false;
    CHECK(marvel_accept_single_hit(&a, 4, 20.0f, &damage) == MARVEL_HIT_NO_HP_CHANGE);
    CHECK(a.hp == 60 && a.used == 4);
    CHECK(marvel_accept_single_hit(&a, 0, 20.0f, &damage) == MARVEL_HIT_INVALID);
    CHECK(marvel_accept_single_hit(&a, 5, NAN, &damage) == MARVEL_HIT_INVALID);
    CHECK(a.used == 4);
    printf("%u Marvel single-hit checks passed\n", checks);
    return EXIT_SUCCESS;
}
#endif
