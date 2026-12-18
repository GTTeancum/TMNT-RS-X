/*
 * Recovered ordinary enemy-dispatch conditions and grounded hurt timing.
 * This intentionally does not choose attacks, reserve slots/tokens, derive
 * proximity, manage grudge attacks, or tick the retail scene scheduler.
 */
#include <stdbool.h>
#include <stdint.h>
#include <math.h>

typedef struct MarvelEnemyGate {
    bool authority, ai_disabled;
    float cooldown;
    bool has_target, slot_occupied;
    unsigned slot_type;
    bool needs_token, ring_owner_attackable, token_held;
    unsigned tokens_total, tokens_in_use, tokens_reserved;
    bool close_to_slot, special_priority, selected_entry_valid;
} MarvelEnemyGate;

enum MarvelEnemyDecision {
    MARVEL_ENEMY_GATED_CLOCK,
    MARVEL_ENEMY_GATED_TARGET_SLOT,
    MARVEL_ENEMY_GATED_TOKEN,
    MARVEL_ENEMY_GATED_PROXIMITY,
    MARVEL_ENEMY_SPECIAL_FIRST,
    MARVEL_ENEMY_NEEDS_VALID_ENTRY,
    MARVEL_ENEMY_ORDINARY_ALLOWED
};

enum MarvelEnemyDecision marvel_ordinary_enemy_gate(MarvelEnemyGate g)
{
    if (!g.authority || g.ai_disabled || !(g.cooldown <= 0.0f))
        return MARVEL_ENEMY_GATED_CLOCK;
    if (!g.has_target || !g.slot_occupied || g.slot_type != 1)
        return MARVEL_ENEMY_GATED_TARGET_SLOT;
    if (g.needs_token && (!g.ring_owner_attackable ||
        (!g.token_held &&
         (uint64_t)g.tokens_in_use + g.tokens_reserved >= g.tokens_total)))
        return MARVEL_ENEMY_GATED_TOKEN;
    if (!g.close_to_slot)
        return MARVEL_ENEMY_GATED_PROXIMITY;
    if (g.special_priority)
        return MARVEL_ENEMY_SPECIAL_FIRST;
    if (!g.selected_entry_valid)
        return MARVEL_ENEMY_NEEDS_VALID_ENTRY;
    return MARVEL_ENEMY_ORDINARY_ALLOWED;
}

/* Entering Hurt starts the timer after damage type and victim factor have
 * resolved. The caller owns hit freeze, movement and animation entry. */
float marvel_hurt_duration(float source_duration, float victim_factor)
{
    return source_duration * victim_factor;
}

/* True signals that the stock unfrozen hurt clock has expired. */
bool marvel_finish_hurt_tick(float *remaining, float dt, bool frozen)
{
    if (frozen)
        return false;
    *remaining -= dt;
    return *remaining <= 0.0f;
}

#ifdef MARVEL_ENEMY_COMBAT_GATE_TEST
#include <stdio.h>
#include <stdlib.h>
static unsigned checks;
#define CHECK(x) do { \
    ++checks; \
    if (!(x)) { fprintf(stderr, "Enemy combat gate failed at line %d\n", __LINE__); return EXIT_FAILURE; } \
} while (0)

int main(void)
{
    MarvelEnemyGate g = {
        .authority=true, .cooldown=0.0f, .has_target=true,
        .slot_occupied=true, .slot_type=1, .needs_token=true,
        .ring_owner_attackable=true, .tokens_total=3,
        .tokens_in_use=1, .tokens_reserved=1, .close_to_slot=true,
        .selected_entry_valid=true
    };
    CHECK(marvel_ordinary_enemy_gate(g) == MARVEL_ENEMY_ORDINARY_ALLOWED);
    g.cooldown = 0.001f;
    CHECK(marvel_ordinary_enemy_gate(g) == MARVEL_ENEMY_GATED_CLOCK);
    g.cooldown = NAN;
    CHECK(marvel_ordinary_enemy_gate(g) == MARVEL_ENEMY_GATED_CLOCK);
    g.cooldown = -0.01f; g.authority = false;
    CHECK(marvel_ordinary_enemy_gate(g) == MARVEL_ENEMY_GATED_CLOCK);
    g.authority = true; g.ai_disabled = true;
    CHECK(marvel_ordinary_enemy_gate(g) == MARVEL_ENEMY_GATED_CLOCK);
    g.ai_disabled = false; g.has_target = false;
    CHECK(marvel_ordinary_enemy_gate(g) == MARVEL_ENEMY_GATED_TARGET_SLOT);
    g.has_target = true; g.slot_type = 2;
    CHECK(marvel_ordinary_enemy_gate(g) == MARVEL_ENEMY_GATED_TARGET_SLOT);
    g.slot_type = 1; g.tokens_reserved = 2;
    CHECK(marvel_ordinary_enemy_gate(g) == MARVEL_ENEMY_GATED_TOKEN);
    g.token_held = true;
    CHECK(marvel_ordinary_enemy_gate(g) == MARVEL_ENEMY_ORDINARY_ALLOWED);
    g.ring_owner_attackable = false;
    CHECK(marvel_ordinary_enemy_gate(g) == MARVEL_ENEMY_GATED_TOKEN);
    g.ring_owner_attackable = true; g.close_to_slot = false; g.special_priority = true;
    CHECK(marvel_ordinary_enemy_gate(g) == MARVEL_ENEMY_GATED_PROXIMITY);
    g.close_to_slot = true; g.selected_entry_valid = false;
    CHECK(marvel_ordinary_enemy_gate(g) == MARVEL_ENEMY_SPECIAL_FIRST);
    g.special_priority = false;
    CHECK(marvel_ordinary_enemy_gate(g) == MARVEL_ENEMY_NEEDS_VALID_ENTRY);
    g.selected_entry_valid = true;
    CHECK(marvel_ordinary_enemy_gate(g) == MARVEL_ENEMY_ORDINARY_ALLOWED);

    float remaining = marvel_hurt_duration(0.5f, 1.5f);
    CHECK(remaining == 0.75f);
    CHECK(!marvel_finish_hurt_tick(&remaining, 0.75f, true));
    CHECK(remaining == 0.75f);
    CHECK(!marvel_finish_hurt_tick(&remaining, 0.5f, false));
    CHECK(remaining == 0.25f);
    CHECK(marvel_finish_hurt_tick(&remaining, 0.25f, false));
    CHECK(remaining == 0.0f);
    printf("%u Marvel enemy dispatch/hurt assertions passed\n", checks);
    return EXIT_SUCCESS;
}
#endif
