/* Post-entry, unobstructed horizontal seek to a granted close slot.
 * This models one deterministic route, not slot arbitration or stock AI.
 */
#include <stdbool.h>
#include <math.h>

typedef struct MarvelEnemySeek1D {
    float x, velocity;
} MarvelEnemySeek1D;

bool marvel_enemy_right_close_slot(float observer_x, float target_x,
        float target_reach, float minimum_reach, float attack_reach,
        float slot_offset, float occupant_offset, float *destination)
{
    if (!destination || !isfinite(observer_x) || !isfinite(target_x) ||
        !isfinite(target_reach) || target_reach < 0 ||
        !isfinite(minimum_reach) || minimum_reach < 0 ||
        !isfinite(attack_reach) || attack_reach < minimum_reach ||
        !isfinite(slot_offset) || slot_offset < 0 || !isfinite(occupant_offset))
        return false;
    float base = target_x + target_reach;
    float lo = base + minimum_reach + slot_offset;
    float hi = base + fmaxf(attack_reach, slot_offset);
    if (!isfinite(lo) || !isfinite(hi) || lo > hi)
        return false;
    float x = fminf(fmaxf(observer_x, lo), hi) + occupant_offset;
    if (!isfinite(x))
        return false;
    *destination = x;
    return true;
}

bool marvel_enemy_seek1d_arrived(MarvelEnemySeek1D actor, float destination)
{
    return fabsf(actor.x - destination) < 6.0f;
}

/* direction=0 starts ordinary deceleration (non-hard-stop attack antic).
 * The FSM should check arrival before calling this physics step. */
bool marvel_enemy_seek1d_step(MarvelEnemySeek1D *actor, int direction,
        float speed, float acceleration, float dt)
{
    if (!actor || direction < -1 || direction > 1 ||
        !isfinite(actor->x) || !isfinite(actor->velocity) ||
        !isfinite(speed) || speed < 0 || !isfinite(acceleration) ||
        acceleration < 0 || !isfinite(dt) || dt < 0)
        return false;
    float goal = speed * (float)direction;
    float change = acceleration * dt;
    if (!isfinite(change))
        return false;
    float v = actor->velocity;
    if (v < goal)
        v = fminf(goal,v+change);
    else if (v > goal)
        v = fmaxf(goal,v-change);
    float x = actor->x+v*dt;
    if (!isfinite(x))
        return false;
    *actor = (MarvelEnemySeek1D){x,v};
    return true;
}

#ifdef MARVEL_ENEMY_SEEK_TEST
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"seek check line %d\n",__LINE__); return EXIT_FAILURE; } } while (0)
int main(void)
{
    float dest;
    CHECK(marvel_enemy_right_close_slot(624,480,8,16,74,16,0,&dest) && dest == 562);
    CHECK(marvel_enemy_right_close_slot(500,480,8,16,74,16,3,&dest) && dest == 523);
    CHECK(marvel_enemy_right_close_slot(540,480,8,16,74,16,0,&dest) && dest == 540);
    CHECK(!marvel_enemy_right_close_slot(540,480,8,16,74,75,0,&dest));
    CHECK(!marvel_enemy_seek1d_arrived((MarvelEnemySeek1D){568,0},562));
    CHECK(marvel_enemy_seek1d_arrived((MarvelEnemySeek1D){567.99f,0},562));
    MarvelEnemySeek1D bug = {624,0};
    for (int n=1; n<=27; ++n) {
        CHECK(!marvel_enemy_seek1d_arrived(bug,562));
        CHECK(marvel_enemy_seek1d_step(&bug,-1,140,1440,1.0f/60.0f));
        if (n==26) CHECK(fabsf(bug.x-569.0f)<0.002f);
    }
    CHECK(fabsf(bug.x-566.6667f)<0.002f && bug.velocity==-140);
    CHECK(marvel_enemy_seek1d_arrived(bug,562));
    CHECK(marvel_enemy_seek1d_step(&bug,0,140,1440,1.0f/60.0f));
    CHECK(bug.velocity==-116);
    for (int n=0; n<6; ++n) CHECK(marvel_enemy_seek1d_step(&bug,0,140,1440,1.0f/60.0f));
    CHECK(fabsf(bug.x-561.0f)<0.002f && bug.velocity==0);
    CHECK(!marvel_enemy_seek1d_step(&bug,1,140,1440,NAN));
    puts("PASS: controlled right-close slot, strict 27-step arrival and antic braking.");
    return EXIT_SUCCESS;
}
#endif
