#include "cooked_gameplay_rules.h"
#include <string.h>

static bool damage(void *ctx,size_t i,const MarvelCookedDamageType *a)
{
    MarvelCookedRules *r=ctx;
    if (i!=r->damage_count||i>=r->damage_capacity) return false;
    r->damage[r->damage_count++]=*a;
    return true;
}
static bool knockdown(void *ctx,size_t i,const MarvelCookedKnockdownType *a)
{
    MarvelCookedRules *r=ctx;
    if (i!=r->knockdown_count||i>=r->knockdown_capacity) return false;
    r->knockdowns[r->knockdown_count++]=*a;
    return true;
}
bool marvel_cooked_rules_load(MarvelCookedRules *r,MarvelCookedBytes b,MarvelCookedGameSettingsIssue *issue)
{
    if (!r||!r->damage||!r->knockdowns) return false;
    r->loaded=false;
    r->damage_count=r->knockdown_count=0;
    const MarvelCookedGameSettingsOps o={.ctx=r,.damage=damage,.knockdown=knockdown};
    if (marvel_cooked_game_settings_read(b,&o,&r->globals,issue)!=MARVEL_GAME_SETTINGS_OK||
        r->damage_count!=r->globals.damage_count||r->knockdown_count!=r->globals.knockdown_count)
        return false;
    r->loaded=true;
    return true;
}

static bool same(MarvelCookedBytes a,MarvelCookedBytes b)
{
    return a.data&&b.data&&a.size==b.size&&memcmp(a.data,b.data,a.size)==0;
}
const MarvelCookedDamageType *marvel_cooked_damage_named(const MarvelCookedRules *r,MarvelCookedBytes n)
{
    if (!r||!r->loaded||!n.size) return NULL;
    for (size_t i=r->damage_count;i!=0;--i)
        if (same(n,r->damage[i-1].name)) return &r->damage[i-1];
    return NULL;
}
const MarvelCookedKnockdownType *marvel_cooked_knockdown_named(const MarvelCookedRules *r,MarvelCookedBytes n)
{
    if (!r||!r->loaded||!n.size) return NULL;
    for (size_t i=r->knockdown_count;i!=0;--i)
        if (same(n,r->knockdowns[i-1].name)) return &r->knockdowns[i-1];
    return NULL;
}
static MarvelStockDamageImpulse impulse(MarvelCookedImpulse a)
{
    return (MarvelStockDamageImpulse){a.speed,a.deceleration};
}
static MarvelStockOptionalImpulse optional(MarvelCookedImpulse a)
{
    return (MarvelStockOptionalImpulse){.has=a.speed!=0.0f||a.deceleration!=0.0f,.value=impulse(a)};
}

bool marvel_cooked_bind_direct_melee(const MarvelCookedRules *r,const MarvelCookedAttackRow *a,
                                    const void *owner,MarvelStockDamageOwnerKind k,
                                    bool owner_is_iplayer,MarvelCookedBoundAttack *out)
{
    if (!a||!out||!owner||a->projectile_count||
        (k!=MARVEL_DAMAGE_DIRECT_PLAYER&&k!=MARVEL_DAMAGE_DIRECT_ENEMY)||
        (a->kind!=MARVEL_ATTACK_PLAYER&&a->kind!=MARVEL_ATTACK_ENEMY&&a->kind!=MARVEL_ATTACK_MELEE))
        return false;
    const MarvelCookedDamageType *d=marvel_cooked_damage_named(r,a->damage_type);
    const MarvelCookedKnockdownType *n=marvel_cooked_knockdown_named(r,a->knockdown_type);
    if (!d) return false; /* KnockdownTypeID may legitimately resolve to null. */

    MarvelCookedBoundAttack b={0};
    b.type=(MarvelStockDamageTypeInput){
        .elemental=(uint32_t)d->elemental,.can_inflict_slowed=d->can_inflict_slowed,
        .can_inflict_cosmic_hold=d->can_inflict_cosmic_hold,.is_shield_breaker=d->is_shield_breaker,
        .does_knockdown=d->does_knockdown,.can_ko=d->can_ko,.can_be_blocked=d->can_be_blocked,
        .can_be_parried=d->can_be_parried,.hurt_duration=d->hurt_duration,
        .hurt_duration_from_enemy=d->hurt_duration_from_enemy,.freeze_duration=d->freeze_duration,
        .pushback=impulse(d->pushback)
    };
    if (n) {
        b.has_knockdown=true;
        b.knockdown=(MarvelStockKnockdownInput){
            .thrown=n->is_thrown,.x=impulse(n->horizontal),.z=impulse(n->vertical),
            .bounce_factor=n->ground_bounce_factor,.vertical_reposition_height=n->vertical_reposition_height,
            .bounce_x=optional(n->ground_horizontal_override),.bounce_z=optional(n->ground_vertical_override)
        };
    }
    b.input=(MarvelStockAttackDamageInput){
        .owner=owner,.attack=a,.owner_kind=k,.owner_is_iplayer=owner_is_iplayer,
        .stats_is_enemy_attack=a->kind==MARVEL_ATTACK_ENEMY,
        .stats_can_initiate_grab=a->kind==MARVEL_ATTACK_ENEMY&&a->tail.enemy.can_initiate_grab,
        .damage=a->damage,.damage_player=a->damage_player,.multi_hit_infinite=a->multi_hit_infinite,
        .multi_hit_boss_only=a->multi_hit_boss_only,.multi_hit_count=a->multi_hit_count,
        .multi_hit_delay=a->multi_hit_delay,.used_for_grab_detection=a->grab_detection,
        .properties=(uint32_t)a->damage_properties,.reaction=(uint32_t)a->reaction,.depth={a->depth[0],a->depth[1]}
    };
    *out=b;
    out->input.type=&out->type;
    out->input.knockdown=b.has_knockdown?&out->knockdown:NULL;
    return true;
}

bool marvel_cooked_damage_numbers(const MarvelCookedRules *r,const MarvelStockGeneratedDamage *a,
    unsigned difficulty,MarvelStockDamageNumbers live,MarvelStockDamageNumbers *out)
{
    if (!r||!r->loaded||!a||!a->type||!out||difficulty>2u) return false;
    const MarvelCookedDifficultyF32 v=r->globals.damage_multiplier;
    live.damage=a->damage;live.player_damage_override=a->damage_player;
    live.use_player_damage_override=a->damage_player_is_present;
    live.actual_damage_element=a->type->elemental;
    live.owner_is_player=a->owner_properties==MARVEL_DAMAGE_DIRECT_PLAYER;
    live.normal_player_difficulty_multiplier=difficulty==0?v.easy:difficulty==1?v.normal:v.hard;
    live.critical_multiplier=r->globals.damage_critical_multiplier;
    live.resist_multiplier=r->globals.damage_resist_multiplier;
    *out=live;
    return true;
}
