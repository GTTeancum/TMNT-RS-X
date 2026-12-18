#include "bug_block.h"

#include <math.h>

void marvel_bug_block_reset(struct MarvelBugBlock *s, const struct MarvelBugBlockConfig *cfg)
{
    s->preventive_remaining = cfg->preventive_period;
    s->hold_remaining = 0.0f;
}

int marvel_bug_block_react(struct MarvelBugBlock *s, const struct MarvelBugBlockConfig *cfg,
                           enum MarvelBlockMode mode, int sender_is_target,
                           int has_damage_type, int can_be_blocked, int can_block,
                           float bug_x, float bug_y, float sender_x, float sender_y,
                           MarvelBlockDraw draw, void *draw_context)
{
    float x, y, magnitude_squared;
    double roll;
    if (!sender_is_target ||
        (mode != MARVEL_BLOCK_IDLE && mode != MARVEL_BLOCK_SEEKING &&
         mode != MARVEL_BLOCK_ROAM) ||
        !has_damage_type || !can_be_blocked || !draw)
        return 0;
    roll = draw(draw_context, MARVEL_BLOCK_DRAW_REACTIVE);
    if (!(roll < (double)cfg->incoming_chance) || !can_block)
        return 0;
    x = bug_x - sender_x;
    y = bug_y - sender_y;
    /* Vector2.Length sums float products, then uses double Sqrt and casts back. */
    magnitude_squared = x * x + y * y;
    if (!((float)sqrt((double)magnitude_squared) < cfg->incoming_max_distance))
        return 0;
    s->hold_remaining = cfg->duration;
    return 1;
}

int marvel_bug_block_idle(struct MarvelBugBlock *s, const struct MarvelBugBlockConfig *cfg,
                          int has_target, int can_block, float dt,
                          MarvelBlockDraw draw, void *draw_context)
{
    if (!can_block)
        return 0;
    if (has_target)
        s->preventive_remaining -= dt;
    else
        s->preventive_remaining = cfg->preventive_period;
    if (!(s->preventive_remaining <= 0.0f))
        return 0;
    s->preventive_remaining = cfg->preventive_period;
    if (!draw || !(draw(draw_context, MARVEL_BLOCK_DRAW_PREVENTIVE) <
                   (double)cfg->preventive_chance))
        return 0;
    s->hold_remaining = cfg->duration;
    return 1;
}

int marvel_bug_block_tick_hold(struct MarvelBugBlock *s, float dt)
{
    s->hold_remaining -= dt;
    return s->hold_remaining <= 0.0f;
}

void marvel_bug_block_after_fsm(struct MarvelBugBlock *s, int is_ko, float dt)
{
    if (!is_ko)
        s->preventive_remaining -= dt;
}

static int faces(float x, int right, float other_x)
{
    return (x - other_x > 0.0f) ? !right : !!right;
}

int marvel_bug_block_choose_shield(const struct MarvelShieldContact *contacts, size_t n,
                                   float attacker_x, int attacker_right,
                                   float victim_x, int victim_right)
{
    size_t i;
    for (i = 0; i < n; ++i) {
        if (contacts[i].box_id < 0)
            continue;
        if (contacts[i].kind == MARVEL_SHIELD_OMNIDIRECTIONAL ||
            (contacts[i].kind == MARVEL_SHIELD_FRONT &&
             faces(attacker_x, attacker_right, victim_x) &&
             faces(victim_x, victim_right, attacker_x)))
            return contacts[i].box_id;
    }
    return -1;
}

int marvel_bug_block_succeeds(int can_be_blocked, int has_valid_shield, int can_block,
                              int is_ko, int hurt, int ko_state, int knockdown,
                              int thrown, int excluded_state_17)
{
    return can_be_blocked && has_valid_shield && can_block &&
           !is_ko && !hurt && !ko_state && !knockdown && !thrown &&
           !excluded_state_17;
}
