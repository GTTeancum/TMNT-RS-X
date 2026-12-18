#include "marvel_enemy_attack_instance_clock.h"

bool marvel_enemy_attack_clock_attach(MarvelEnemyAttackClockView *out,
    MarvelEnemyAttackInstanceClock *bank,size_t bank_count,size_t melee_count,size_t ranged_count)
{
    if(!out||(!bank&&bank_count)||melee_count>bank_count||
       ranged_count!=bank_count-melee_count)
        return false;
    *out=(MarvelEnemyAttackClockView){bank,melee_count,ranged_count};
    return true;
}

void marvel_enemy_attack_clock_reset_instances(const MarvelEnemyAttackClockView *v)
{
    for(size_t i=0;i<v->melee_count+v->ranged_count;++i)
        v->bank[i]=(MarvelEnemyAttackInstanceClock){0.0f,0.0f};
}

void marvel_enemy_attack_clock_tick(const MarvelEnemyAttackClockView *v,
    float *selection_timer,float delta)
{
    if(*selection_timer>0.0f) *selection_timer-=delta;
    for(size_t i=0;i<v->melee_count+v->ranged_count;++i){
        MarvelEnemyAttackInstanceClock *clock=v->bank+i;
        if(clock->cooldown>0.0f) clock->cooldown-=delta;
        else clock->priority_timer+=delta;
    }
}

MarvelEnemyAttackInstanceClock *marvel_enemy_attack_clock_entry(
    const MarvelEnemyAttackClockView *v,bool ranged,size_t settings_index)
{
    if(!v||settings_index>=(ranged?v->ranged_count:v->melee_count)) return NULL;
    return v->bank+(ranged?v->melee_count:0)+settings_index;
}

void marvel_enemy_attack_clock_apply_cooldown(MarvelEnemyAttackInstanceClock *entry,float authored)
{
    entry->cooldown=authored;
    entry->priority_timer=0.0f;
}
