#include "cooked_attack_list.h"
#include <string.h>

#define TAG(x) "ParisSerializer." #x "ReadWriter"
#define I marvel_cooked_i32
#define F marvel_cooked_f32
#define B marvel_cooked_flag
#define S marvel_cooked_string
#define G marvel_cooked_guid
#define T MarvelCookedReader

static bool n(T *r,const char *name)
{
    MarvelCookedBytes b;
    return S(r,&b)&&marvel_cooked_string_equals(b,name);
}
static bool ff(T *r,float *v,size_t count)
{
    for (size_t i=0;i<count;++i) if (!F(r,v+i)) return false;
    return true;
}
static bool ii(T *r,int32_t *v,size_t count)
{
    for (size_t i=0;i<count;++i) if (!I(r,v+i)) return false;
    return true;
}
static bool strings(T *r,const char *tag,MarvelCookedBytes *a,MarvelCookedBytes *b)
{
    return n(r,tag)&&S(r,a)&&S(r,b);
}
static bool anim(T *r,MarvelCookedBytes *a)
{
    return n(r,TAG(AnimationID))&&S(r,a);
}
static bool group(T *r,MarvelCookedAttackGroup *a)
{
    return n(r,TAG(AttackAnimationGroup))&&anim(r,&a->loop)&&anim(r,&a->recovery)&&
           anim(r,&a->start)&&F(r,&a->loop_seconds)&&I(r,&a->repeat_count)&&
           I(r,&a->loop_setting);
}
static bool core(T *r,MarvelCookedAttackRow *a)
{
    return I(r,&a->attacker_effect)&&F(r,&a->attacker_hspeed_on_hit)&&
           F(r,&a->attacker_vimpulse_on_hit)&&F(r,&a->shake_seconds)&&ff(r,a->shake_xy,2)&&
           F(r,&a->cosmic_hold_seconds)&&F(r,&a->damage)&&F(r,&a->damage_player)&&
           I(r,&a->damage_properties)&&
           strings(r,TAG(DamageTypeID),&a->damage_type_indexed,&a->damage_type)&&
           ff(r,a->depth,2)&&I(r,&a->energy_drain)&&I(r,&a->hit_direction)&&
           G(r,&a->id)&&B(r,&a->grab_detection)&&
           strings(r,TAG(KnockdownTypeID),&a->knockdown_type_indexed,&a->knockdown_type)&&
           B(r,&a->multi_hit_boss_only)&&I(r,&a->multi_hit_count)&&
           F(r,&a->multi_hit_delay)&&B(r,&a->multi_hit_infinite)&&
           S(r,&a->name)&&I(r,&a->reaction);
}
bool marvel_cooked_attack_projectile_step(T *r,MarvelCookedProjectileStep *a)
{
    static const char owned_ref_type[]="ParisSerializer.DerivedAttackIDReadWriter"
        "`1[[Paris.Game.Attacks.ProjectileAttackStats, Game, Version=1.0.0.12208,"
        " Culture=neutral, PublicKeyToken=null]]";
    return r&&a&&ff(r,a->direction,3)&&ff(r,a->offset,3)&&
           n(r,owned_ref_type)&&G(r,&a->indexed)&&G(r,&a->id)&&G(r,&a->derived_id)&&
           I(r,&a->range_adjustment);
}
static bool melee(T *r,MarvelCookedAttackRow *a)
{
    int32_t count;
    for (size_t i=0;i<MARVEL_ATTACK_GROUP_COUNT;++i)
        if (!group(r,&a->group[i])) return false;
    if (!F(r,&a->vertical_gravity_factor)||!B(r,&a->enable_vertical_antic)||
        !B(r,&a->enable_vertical_delivery)||!F(r,&a->vertical_antic_speed)||
        !B(r,&a->reach_adds_projectile)||!B(r,&a->reach_override_enabled)||
        !ii(r,a->reach_rect,4)||!B(r,&a->bypass_ground_for_displacement)||
        !B(r,&a->stop_displacement_on_impact)||!B(r,&a->displace_while_stationary)||
        !B(r,&a->hard_stop_on_start)||!F(r,&a->homing_length)||!F(r,&a->homing_radius)||
        !ff(r,a->horizontal_impulse,2)||!B(r,&a->keep_antic_speed)||
        !B(r,&a->keep_speed_if_combo)||!I(r,&count)||count<0||
        (size_t)count>(r->bytes.size-r->at)/28u)
        return false;
    const size_t from=r->at;
    for (int32_t i=0;i<count;++i) {
        MarvelCookedProjectileStep ignored;
        if (!marvel_cooked_attack_projectile_step(r,&ignored)) return false;
    }
    a->projectile_count=(size_t)count;
    a->projectile_steps=(MarvelCookedBytes){r->bytes.data+from,r->at-from};
    return ff(r,a->vertical_impulse,2);
}
static bool row(T *r,MarvelCookedAttackRow *a)
{
    MarvelCookedBytes tag;
    if (!S(r,&tag)) return false;
    if (marvel_cooked_string_equals(tag,TAG(AttackStats))) a->kind=MARVEL_ATTACK_PLAIN;
    else if (marvel_cooked_string_equals(tag,TAG(MeleeAttackStats))) a->kind=MARVEL_ATTACK_MELEE;
    else if (marvel_cooked_string_equals(tag,TAG(EnemyAttackStats))) a->kind=MARVEL_ATTACK_ENEMY;
    else if (marvel_cooked_string_equals(tag,TAG(PlayerAttackStats))) a->kind=MARVEL_ATTACK_PLAYER;
    else if (marvel_cooked_string_equals(tag,TAG(ProjectileAttackStats))) a->kind=MARVEL_ATTACK_PROJECTILE;
    else return false;

    if (!core(r,a)) return false;
    switch (a->kind) {
    case MARVEL_ATTACK_PLAIN: return true;
    case MARVEL_ATTACK_MELEE: return melee(r,a);
    case MARVEL_ATTACK_ENEMY:
        return melee(r,a)&&B(r,&a->tail.enemy.can_initiate_grab)&&
               F(r,&a->tail.enemy.minimum_grab_seconds)&&B(r,&a->tail.enemy.retarget)&&
               B(r,&a->tail.enemy.face);
    case MARVEL_ATTACK_PLAYER:
        return melee(r,a)&&I(r,&a->tail.player.ammo)&&I(r,&a->tail.player.energy)&&
               B(r,&a->tail.player.cancelable)&&B(r,&a->tail.player.jump_cancelable)&&
               F(r,&a->tail.player.vacuum_force)&&F(r,&a->tail.player.vacuum_radius);
    case MARVEL_ATTACK_PROJECTILE:
        return ff(r,a->tail.projectile.acceleration,3)&&B(r,&a->tail.projectile.apply_game_gravity)&&
               B(r,&a->tail.projectile.can_friendly_fire)&&B(r,&a->tail.projectile.can_hurt_owner)&&
               F(r,&a->tail.projectile.gravity_factor)&&B(r,&a->tail.projectile.direction_from_max_speed)&&
               ff(r,a->tail.projectile.max_speed,3)&&S(r,&a->tail.projectile.path)&&
               I(r,&a->tail.projectile.pool_size)&&I(r,&a->tail.projectile.reach)&&
               B(r,&a->tail.projectile.reuse_damage_id)&&ff(r,a->tail.projectile.speed,3);
    }
    return false;
}

static bool same(MarvelCookedGuid x,MarvelCookedGuid y)
{
    return memcmp(x.identity,y.identity,sizeof x.identity)==0;
}
bool marvel_cooked_attack_list_find(MarvelCookedBytes bytes,const MarvelCookedAttackLookup *want,
                                   size_t count,MarvelCookedAttackRow *out)
{
    T r={.bytes=bytes};
    int32_t length;
    if ((count&&(!want||!out))||!n(&r,TAG(AttackList))||!I(&r,&length)||length<0||
        (size_t)length>(r.bytes.size-r.at)/16u)
        return false;
    /* Each authored attack has at least these 16 bytes. Caller-owned match
     * storage keeps this whole table streaming on a 64 MiB target. */
    const MarvelCookedGuid none={{0}};
    for (size_t i=0;i<count;++i) {
        if (same(want[i].id,none)||(unsigned)want[i].required_class>MARVEL_ATTACK_PROJECTILE) return false;
        out[i]=(MarvelCookedAttackRow){0};
    }
    for (int32_t row_index=0;row_index<length;++row_index) {
        MarvelCookedAttackRow a={0};
        if (!row(&r,&a)) goto bad;
        for (size_t i=0;i<count;++i) if (same(want[i].id,a.id)) {
            /* Duplicate requested ID is ambiguous; reject instead of
             * treating a neighboring object as a substitute. */
            if (a.kind!=want[i].required_class || out[i].name.data) goto bad;
            out[i]=a;
        }
    }
    if (r.at!=r.bytes.size) goto bad;
    for (size_t i=0;i<count;++i) if (!out[i].name.data) goto bad;
    return true;

bad:
    for (size_t i=0;i<count;++i) out[i]=(MarvelCookedAttackRow){0};
    return false;
}
bool marvel_cooked_attack_list_validate(MarvelCookedBytes bytes)
{
    return marvel_cooked_attack_list_find(bytes,NULL,0,NULL);
}
bool marvel_cooked_character_attack_ref(T *r,MarvelCookedAttackReference *a)
{
    return r&&a&&n(r,TAG(CharacterAttackInfo))&&n(r,TAG(AttackID))&&
           G(r,&a->indexed)&&G(r,&a->id);
}
