#include "cooked_stage01_attack_bind.h"
#include <stddef.h>
#include <math.h>
#include <string.h>

typedef struct NeedField {
    const char *name;
    size_t offset;
    MarvelCookedRoleValueKind kind;
    size_t width;
    const char *wire;
} NeedField;
#define FIELD(n,m,k,w,t) { #n, offsetof(MarvelCookedBugEntry,m), MARVEL_ROLE_##k, w, t }
#define INT(n,m) FIELD(n,m,I32,1,NULL)
#define NUM(n,m) FIELD(n,m,F32,1,NULL)
#define FLAG(n,m) FIELD(n,m,BOOL,1,NULL)
static const NeedField need[]={
    FIELD(AttackGroup,group,GUID,2,"ParisSerializer.EnemyAttackGroupIDReadWriter"),
    FIELD(AttackList,step_count,LIST_COUNT,0,NULL),
    INT(Chance,weight),INT(ChanceBlockCounterReaction,block_counter),
    INT(ChanceGrudgeReaction,grudge),INT(ChancePostGrudgeReaction,post_grudge),
    INT(ChanceProximityReaction,proximity),NUM(Cooldown,cooldown),
    FLAG(DirectionDown,down),FLAG(DirectionStraight,straight),FLAG(DirectionUp,up),
    FIELD(EnemyAttackState,state_indexed,STRING,2,"ParisSerializer.EnemyAttackStateIDReadWriter"),
    INT(ExtraChancePrioritized,extra_chance),FLAG(HasLimitedReachProjectile,limited_projectile),
    FIELD(HPRequirements,hp,F32,2,NULL),FIELD(ID,id,GUID,1,NULL),
    NUM(MinDistance,min_distance),NUM(PostRecoveryMovementDelay,post_recovery_move_delay),
    NUM(PrioritizeDelay,priority_delay),FLAG(RequireCombatSlot,requires_slot),
    FLAG(RequireFlight,requires_flight),FLAG(RequireGround,requires_ground),
    FLAG(RequireMoveToRangeDistance,move_to_range),FLAG(RequiresMoveToSpecificSpot,move_to_position)
};
_Static_assert(sizeof need/sizeof *need<32,"attack evidence mask too small");
#undef FIELD
#undef INT
#undef NUM
#undef FLAG

static bool is(const char *a,const char *b) { return a&&b&&!strcmp(a,b); }
static bool scalar_into(MarvelCookedBugEntry *a,const NeedField *d,const MarvelCookedRoleField *f)
{
    unsigned char *out=(unsigned char *)a+d->offset;
    if (f->kind!=d->kind||f->width!=d->width||
        (d->wire?!marvel_cooked_string_equals(f->wire_type,d->wire):f->wire_type.size!=0))
        return false;
    switch (d->kind) {
    case MARVEL_ROLE_BOOL: memcpy(out,&f->value.flag,sizeof f->value.flag); return true;
    case MARVEL_ROLE_I32: memcpy(out,f->value.intv,d->width*sizeof f->value.intv[0]); return true;
    case MARVEL_ROLE_F32: memcpy(out,f->value.floatv,d->width*sizeof f->value.floatv[0]); return true;
    case MARVEL_ROLE_GUID:
        if (d->width==2) {
            const MarvelCookedAttackReference pair={f->value.guid[0],f->value.guid[1]};
            memcpy(out,&pair,sizeof pair);
        } else memcpy(out,f->value.guid,sizeof f->value.guid[0]);
        return true;
    case MARVEL_ROLE_STRING:
        if (d->width!=2) return false;
        a->state_indexed=f->value.text[0];
        a->state=f->value.text[1];
        return true;
    case MARVEL_ROLE_LIST_COUNT:
        if (!f->value.count||f->value.count>MARVEL_BUG_COOKED_STEPS_LIMIT) return false;
        a->step_count=f->value.count;
        return true;
    default: return false;
    }
}

bool marvel_stage01_actor_bug_attacks(const MarvelStage01TypedCatalog *c,MarvelCookedGuid actor,
                                      MarvelCookedBytes table,MarvelCookedOpeningBugAttacks *out)
{
    if (!c||!out||!c->fields||c->field_count>c->field_capacity) return false;
    const MarvelStage01TypedActor *a=marvel_stage01_typed_actor(c,actor);
    if (!a||a->type!=MARVEL_COOKED_STAGE_ENEMY||a->is_texture||
        a->first_field>c->field_count||a->field_count>c->field_count-a->first_field)
        return false;
    const MarvelCookedRoleField *melee=marvel_stage01_typed_scalar(c,a,"Enemy","MeleeAttacks");
    const MarvelCookedRoleField *ranged=marvel_stage01_typed_scalar(c,a,"Enemy","RangedAttacks");
    const MarvelCookedRoleField *prox=marvel_stage01_typed_scalar(c,a,"Enemy","ProximitySelfDestructEnabled");
    if (!melee||melee->kind!=MARVEL_ROLE_LIST_COUNT||melee->value.count!=MARVEL_BUG_COOKED_ENTRIES||
        !ranged||ranged->kind!=MARVEL_ROLE_LIST_COUNT||ranged->value.count||
        !prox||prox->kind!=MARVEL_ROLE_BOOL||prox->value.flag)
        return false;

    MarvelCookedBugEntry entries[MARVEL_BUG_COOKED_ENTRIES]={0};
    uint32_t seen[MARVEL_BUG_COOKED_ENTRIES]={0};
    unsigned steps[MARVEL_BUG_COOKED_ENTRIES]={0};
    const size_t fields=sizeof need/sizeof *need;
    for (size_t i=0;i<a->field_count;++i) {
        const MarvelCookedRoleField *f=c->fields+a->first_field+i;
        if (!f->depth||!is(f->list[0],"MeleeAttacks")) continue;
        const size_t row=f->index[0];
        if (row>=MARVEL_BUG_COOKED_ENTRIES) return false;
        if (f->depth==1&&is(f->owner,"EnemyAttackSettings")) {
            bool found=false;
            for (size_t j=0;j<fields;++j) if (is(f->name,need[j].name)) {
                const uint32_t bit=UINT32_C(1)<<j;
                if ((seen[row]&bit)||!scalar_into(&entries[row],&need[j],f)) return false;
                seen[row]|=bit; found=true; break;
            }
            if (!found) return false;
        } else if (f->depth==2&&is(f->list[1],"AttackList")&&
                   is(f->owner,"CharacterAttackInfo")&&is(f->name,"AttackID")&&
                   f->kind==MARVEL_ROLE_GUID&&f->width==2&&
                   marvel_cooked_string_equals(f->wire_type,"ParisSerializer.AttackIDReadWriter")) {
            const size_t j=f->index[1];
            if (j>=MARVEL_BUG_COOKED_STEPS_LIMIT||(steps[row]&(1u<<j))) return false;
            entries[row].step[j]=(MarvelCookedAttackReference){f->value.guid[0],f->value.guid[1]};
            steps[row]|=1u<<j;
        } else return false;
    }
    for (size_t i=0;i<MARVEL_BUG_COOKED_ENTRIES;++i)
        if (seen[i]!=(UINT32_C(1)<<fields)-1u||steps[i]!=(1u<<entries[i].step_count)-1u)
            return false;
    return marvel_cooked_opening_bug_attacks(table,entries,out);
}

static bool first_normal_clock(const MarvelCookedRoleField *f,size_t width,float *out)
{
    if (!f||f->kind!=MARVEL_ROLE_F32||f->width!=width||f->wire_type.size) return false;
    for (size_t i=0;i<width;++i) if (!isfinite(f->value.floatv[i])) return false;
    for (size_t i=0;i<width;++i) out[i]=f->value.floatv[i];
    return true;
}
bool marvel_stage01_actor_bug_ai_config(const MarvelStage01TypedCatalog *c,MarvelCookedGuid actor,
                                        const MarvelCookedOpeningBugAttacks *closed,
                                        MarvelBugOffenseConfig *out)
{
    if (!c||!closed||!out||c->field_count>c->field_capacity) return false;
    const MarvelStage01TypedActor *a=marvel_stage01_typed_actor(c,actor);
    if (!a||a->type!=MARVEL_COOKED_STAGE_ENEMY||a->is_texture) return false;
    for (size_t i=0;i<MARVEL_BUG_COOKED_ENTRIES;++i)
        if (!closed->entry[i].step_count||closed->strike[i].kind!=MARVEL_ATTACK_ENEMY||
            closed->entry[i].block_counter||closed->entry[i].grudge||
            closed->entry[i].post_grudge||closed->entry[i].proximity) return false;
    float distance[2],idle[2],busy[2],attack[2],ranged[3];
    if (!first_normal_clock(marvel_stage01_typed_scalar(c,a,"Enemy","DistanceCheckTime"),2,distance)||
        !first_normal_clock(marvel_stage01_typed_scalar(c,a,"Enemy","RoamingIdleTime"),2,idle)||
        !first_normal_clock(marvel_stage01_typed_scalar(c,a,"Enemy","RoamingMinimumWalkTime"),2,busy)||
        !first_normal_clock(marvel_stage01_typed_scalar(c,a,"Enemy","RoamingDuringAttackTime"),2,attack)||
        !first_normal_clock(marvel_stage01_typed_scalar(c,a,"Enemy","AttackQuickRangedCheckInterval"),3,ranged))
        return false;
    const MarvelCookedRoleField *offense=marvel_stage01_typed_scalar(c,a,"Enemy","WeightAttack");
    const MarvelCookedRoleField *grab=marvel_stage01_typed_scalar(c,a,"Enemy","WeightGrab");
    if (!offense||!grab||offense->kind!=MARVEL_ROLE_I32||grab->kind!=MARVEL_ROLE_I32||
        offense->width!=1||grab->width!=1||offense->wire_type.size||grab->wire_type.size)
        return false;
    *out=(MarvelBugOffenseConfig){
        .zero_authored_reaction_weights=true,.attack_weight=offense->value.intv[0],
        .grab_weight=grab->value.intv[0],.distance_lo=distance[0],.distance_hi=distance[1],
        .roam_idle_lo=idle[0],.roam_idle_hi=idle[1],.roam_busy_lo=busy[0],.roam_busy_hi=busy[1],
        .roam_during_attack_lo=attack[0],.roam_during_attack_hi=attack[1],
        .quick_ranged_interval_normal=ranged[1]
    };
    return true;
}
