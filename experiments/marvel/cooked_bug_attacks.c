#include "cooked_bug_attacks.h"
#include <math.h>
#include <string.h>
#define TAG(x) "ParisSerializer." #x "ReadWriter"
#define I marvel_cooked_i32
#define F marvel_cooked_f32
#define B marvel_cooked_flag
#define S marvel_cooked_string
#define G marvel_cooked_guid

static bool named(MarvelCookedReader *r,const char *name)
{
    MarvelCookedBytes b;
    return S(r,&b)&&marvel_cooked_string_equals(b,name);
}
static bool guid_eq(MarvelCookedGuid x,MarvelCookedGuid y)
{
    return memcmp(x.identity,y.identity,sizeof x.identity)==0;
}
static bool distinct(MarvelCookedGuid x,MarvelCookedGuid y)
{
    return !guid_eq(x,y);
}
static bool same_name(MarvelCookedBytes a,MarvelCookedBytes b)
{
    return a.data&&b.data&&a.size==b.size&&memcmp(a.data,b.data,a.size)==0;
}
static bool matched(MarvelCookedAttackReference a)
{
    return guid_eq(a.indexed,a.id);
}
static bool entry(MarvelCookedReader *r,MarvelCookedBugEntry *a)
{
    int32_t count;
    if (!named(r,TAG(EnemyAttackSettings))||!named(r,TAG(EnemyAttackGroupID))||
        !G(r,&a->group.indexed)||!G(r,&a->group.id)||!I(r,&count)||
        count<1||count>MARVEL_BUG_COOKED_STEPS_LIMIT)
        return false;
    a->step_count=(size_t)count;
    for (int32_t i=0;i<count;++i)
        if (!marvel_cooked_character_attack_ref(r,&a->step[i])) return false;
    return I(r,&a->weight)&&I(r,&a->block_counter)&&I(r,&a->grudge)&&
           I(r,&a->post_grudge)&&I(r,&a->proximity)&&F(r,&a->cooldown)&&
           B(r,&a->down)&&B(r,&a->straight)&&B(r,&a->up)&&
           named(r,TAG(EnemyAttackStateID))&&S(r,&a->state_indexed)&&S(r,&a->state)&&
           I(r,&a->extra_chance)&&B(r,&a->limited_projectile)&&F(r,&a->hp[0])&&
           F(r,&a->hp[1])&&G(r,&a->id)&&F(r,&a->min_distance)&&
           F(r,&a->post_recovery_move_delay)&&F(r,&a->priority_delay)&&
           B(r,&a->requires_slot)&&B(r,&a->requires_flight)&&B(r,&a->requires_ground)&&
           B(r,&a->move_to_range)&&B(r,&a->move_to_position);
}
bool marvel_cooked_opening_bug_attack_entries(MarvelCookedReader *r,
                                             MarvelCookedBugEntry out[MARVEL_BUG_COOKED_ENTRIES])
{
    int32_t count,minimum_distance;
    float proximity_delay,proximity_radius;
    bool proximity_enabled;
    MarvelCookedBugEntry a[MARVEL_BUG_COOKED_ENTRIES]={0};
    if (!r||!out) return false;
    MarvelCookedReader view=*r;
    if (!I(&view,&count)||count!=MARVEL_BUG_COOKED_ENTRIES) return false;
    for (size_t i=0;i<MARVEL_BUG_COOKED_ENTRIES;++i)
        if (!entry(&view,&a[i])) return false;
    if (!F(&view,&proximity_delay)||!F(&view,&proximity_radius)||
        !B(&view,&proximity_enabled)||proximity_enabled||!I(&view,&minimum_distance)||
        !I(&view,&count)||count!=0)
        return false;
    memcpy(out,a,sizeof a);
    *r=view;
    return true;
}
static bool opener_entries(const MarvelCookedBugEntry *a)
{
    const MarvelCookedGuid zero={{0}};
    if (a[0].step_count!=1||a[1].step_count!=3||a[2].step_count!=1||
        !guid_eq(a[0].group.id,a[1].group.id)||guid_eq(a[0].group.id,zero)||
        !guid_eq(a[2].group.id,zero)||!guid_eq(a[0].step[0].id,a[1].step[0].id)||
        !guid_eq(a[0].step[0].id,a[1].step[1].id)||
        !distinct(a[0].step[0].id,a[1].step[2].id)||
        !distinct(a[0].step[0].id,a[2].step[0].id)||
        !distinct(a[1].step[2].id,a[2].step[0].id))
        return false;
    for (size_t i=0;i<MARVEL_BUG_COOKED_ENTRIES;++i) {
        const bool upward=i==2;
        const char *state=upward?"JumpAttack":"AttackMelee";
        if (!marvel_cooked_string_equals(a[i].state,state)||
            !same_name(a[i].state,a[i].state_indexed)||!matched(a[i].group)||
            a[i].weight<=0||a[i].block_counter||a[i].grudge||a[i].post_grudge||a[i].proximity||
            a[i].down||a[i].straight==upward||a[i].up!=upward||
            a[i].limited_projectile||!a[i].requires_slot||a[i].requires_flight||
            a[i].requires_ground||a[i].move_to_range||a[i].move_to_position||
            !isfinite(a[i].cooldown)||!isfinite(a[i].hp[0])||!isfinite(a[i].hp[1])||
            !isfinite(a[i].min_distance)||!isfinite(a[i].post_recovery_move_delay)||
            !isfinite(a[i].priority_delay))
            return false;
        for (size_t j=0;j<a[i].step_count;++j)
            if (!matched(a[i].step[j])||guid_eq(a[i].step[j].id,zero)) return false;
    }
    return true;
}
bool marvel_cooked_bug_native_strike(const MarvelCookedAttackRow *a,MarvelBugStrikeProfile role,
                                    uintptr_t handle,MarvelBugStrikeSpec *s)
{
    if (!s||!a||!handle||a->kind!=MARVEL_ATTACK_ENEMY||a->projectile_count||
        a->tail.enemy.can_initiate_grab||a->tail.enemy.retarget||!a->tail.enemy.face||
        a->enable_vertical_antic||a->enable_vertical_delivery||
        a->homing_length!=0.0f||a->homing_radius!=0.0f||
        !isfinite(a->damage)||!isfinite(a->damage_player)||
        !isfinite(a->depth[0])||!isfinite(a->depth[1])||
        !isfinite(a->horizontal_impulse[0])||!isfinite(a->horizontal_impulse[1])||
        !isfinite(a->vertical_impulse[0])||!isfinite(a->vertical_impulse[1]))
        return false;
    for (size_t i=0;i<MARVEL_ATTACK_GROUP_COUNT;++i)
        if (i!=MARVEL_ATTACK_NORMAL&&(a->group[i].start.size||a->group[i].loop.size||
                                      a->group[i].recovery.size))
            return false;
    const bool jump=role==MARVEL_BUG_STRIKE_JUMP;
    const MarvelCookedAttackGroup *normal=&a->group[MARVEL_ATTACK_NORMAL];
    if ((!jump&&role!=MARVEL_BUG_STRIKE_ATTACK1&&role!=MARVEL_BUG_STRIKE_ATTACK3)||
        !normal->start.size||(normal->loop.size!=0)!=jump||(normal->recovery.size!=0)!=jump||
        normal->loop_setting!=(jump?2:0)||!isfinite(normal->loop_seconds))
        return false;
    *s=(MarvelBugStrikeSpec){
        .kind=role,.original_attack=handle,.start=normal->start,.loop=normal->loop,
        .recovery=normal->recovery,.loop_setting=(unsigned)normal->loop_setting,
        .authored_loop_seconds=normal->loop_seconds,.known_only_normal=true,
        .hard_stop=a->hard_stop_on_start,.keep_antic_speed=a->keep_antic_speed,
        .keep_combo_speed=a->keep_speed_if_combo,.vertical_antic=a->enable_vertical_antic,
        .vertical_delivery=a->enable_vertical_delivery,.homing_length=a->homing_length,
        .homing_radius=a->homing_radius,.projectile_count=0
    };
    return true;
}
bool marvel_cooked_opening_bug_attacks(MarvelCookedBytes table,
                                      const MarvelCookedBugEntry a[MARVEL_BUG_COOKED_ENTRIES],
                                      MarvelCookedOpeningBugAttacks *out)
{
    MarvelCookedOpeningBugAttacks local={0};
    if (!a||!out||!opener_entries(a)) return false;
    const MarvelCookedAttackLookup want[MARVEL_BUG_COOKED_UNIQUE_STRIKES]={
        {a[0].step[0].id,MARVEL_ATTACK_ENEMY},
        {a[1].step[2].id,MARVEL_ATTACK_ENEMY},
        {a[2].step[0].id,MARVEL_ATTACK_ENEMY}
    };
    /* Use lookup solely as content verification. Real cast handles refer to
     * stable retained rows rather than to this temporary stack copy. */
    if (!marvel_cooked_attack_list_find(table,want,MARVEL_BUG_COOKED_UNIQUE_STRIKES,local.strike))
        return false;
    for (size_t i=0;i<MARVEL_BUG_COOKED_UNIQUE_STRIKES;++i) {
        MarvelBugStrikeSpec check;
        if (!marvel_cooked_bug_native_strike(&local.strike[i],
            (MarvelBugStrikeProfile)(MARVEL_BUG_STRIKE_ATTACK1+(int)i),1,&check))
            return false;
    }
    memcpy(local.entry,a,sizeof local.entry);
    *out=local;
    return true;
}
