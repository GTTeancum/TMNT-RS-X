#include "stock_receiver_hit.h"
#include <math.h>

static bool ordinary(const MarvelStockReceiver *r)
{
    return r&&r->rules&&r->rules->loaded&&r->health&&r->quick&&
           (unsigned)r->kind<=MARVEL_RECEIVER_GARBAGE_002&&r->difficulty<=2u;
}
static bool read(const MarvelStockReceiver *r,uintptr_t result,MarvelStockReceiverView *v)
{
    return r->ops.read_live&&r->ops.read_live(r->ops.ctx,result,v)&&v->authority&&!v->unsupported_rule;
}
static bool inputs(MarvelStockReceiver *r,uintptr_t cast,uintptr_t result,MarvelStockReceiverView *v,
                   const MarvelStockGeneratedDamage **d,MarvelStockDamageNumbers *num)
{
    if (!ordinary(r)||!cast||!result||!r->ops.read_cast||
        !r->ops.read_cast(r->ops.ctx,cast,d)||!*d||!(*d)->type||!(*d)->owner||
        !(*d)->attack||(*d)->used_for_grab_detection||(*d)->multi_hit_count>0||
        ((*d)->has_knockdown_values&&(*d)->knockdown_values.thrown)||!read(r,result,v))
        return false;
    v->damage_observations.target_is_player=r->kind==MARVEL_RECEIVER_PLAYER;
    v->damage_observations.target_is_enemy=r->kind==MARVEL_RECEIVER_BUG;
    return marvel_cooked_damage_numbers(r->rules,*d,r->difficulty,v->damage_observations,num);
}
bool marvel_stock_receiver_register_hit(MarvelStockReceiver *r,float effective)
{
    return ordinary(r)&&marvel_hurt_register_positive(r->quick,effective);
}
bool marvel_stock_receiver_effective(MarvelStockReceiver *r,uintptr_t cast,uintptr_t result,float *out)
{
    MarvelStockReceiverView v={0};
    MarvelStockDamageNumbers num;
    MarvelStockEffectiveDamage e;
    const MarvelStockGeneratedDamage *d=NULL;
    if (!out||!inputs(r,cast,result,&v,&d,&num)||!marvel_stock_effective_damage(num,&e))
        return false;
    *out=e.damage;
    return true;
}
static bool garbage_hurt(MarvelStockReceiver *r,const MarvelStockHurtPrepared *p,uint32_t properties,
                         const MarvelStockEnemyHurtOps *rules,MarvelStockHurtHealthOutcome *out)
{
    /* Real Breakable inherits NonPlayerCharacter.Hurt and returns true for
     * CanIncreasePlayerCombo. Numeric target is not an Enemy for elemental
     * weakness/resistance; CanDie is false, but DamageTaker can be dead. */
    if (!marvel_stock_hurt_health(r->health,p,properties,out)) return false;
    if (out->accepted&&rules->can_increase_player_combo&&rules->has_direct_player_owner&&p->numbers.damage>0.0f) {
        if (!rules->increase_player_combo) return false;
        rules->increase_player_combo(rules->ctx,!rules->player_attack_stats||rules->attack_energy_cost==0,
                                     rules->hero_swap_attack);
    }
    out->dead_after=r->health->hp<=0;
    return true;
}
static bool target_change(const MarvelStockReceiver *r,unsigned id,uintptr_t result,
                          const MarvelOrdinaryHitResult *hit)
{
    if (r->kind==MARVEL_RECEIVER_BUG)
        return marvel_stock_receiver_fsm_change_incoming(r->reaction_fsm,id,result,hit);
    return r->kind==MARVEL_RECEIVER_PLAYER&&
           marvel_stock_player_receiver_change_incoming(r->player_fsm,id,result,hit);
}
static bool stagger_if_needed(const MarvelStockReceiver *r,uintptr_t result,MarvelStockReceiverView v,
                              const MarvelStockGeneratedDamage *d,bool *done)
{
    *done=false;
    if (v.passed_through_shield) {
        if (!r->ops.try_stagger||!r->ops.try_stagger(r->ops.ctx,done)) return false;
        if (*done) return true;
    }
    if (d->can_inflict_sonic_stagger&&!read(r,result,&v)) return false;
    *done=d->can_inflict_sonic_stagger&&v.already_staggered;
    return true;
}
static bool process_player(MarvelStockReceiver *r,uintptr_t result,MarvelStockReceiverView v,
                           const MarvelStockGeneratedDamage *d,const MarvelOrdinaryHitResult *hit)
{
    const MarvelStockReceiverOps *o=&r->ops;
    if ((hit->kind==MARVEL_HIT_NORMAL||hit->kind==MARVEL_HIT_KNOCKDOWN)&&
        (!o->player_stop_special_hold||!o->player_stop_special_hold(o->ctx)))
        return false;
    if (!read(r,result,&v)) return false;
    if (hit->kind==MARVEL_HIT_KNOCKDOWN ||
        (hit->kind==MARVEL_HIT_NORMAL&&(hit->data.reaction_bits&1u)&&!v.on_ground&&!v.in_grab_reaction)) {
        if (!target_change(r,30,result,hit)) return false;
    } else if (hit->kind==MARVEL_HIT_NORMAL&&(hit->data.reaction_bits&1u)) {
        bool done;
        if (!stagger_if_needed(r,result,v,d,&done)) return false;
        if (done) return true; /* stock return precedes the StopGrab tail */
        if (!target_change(r,28,result,hit)) return false;
    } else if (hit->kind==MARVEL_HIT_ARMOR) {
        if (!o->instant_nonfatal_armor_reaction||!o->instant_nonfatal_armor_reaction(o->ctx,3,result))
            return false;
    } else if (hit->kind!=MARVEL_HIT_NORMAL&&hit->kind!=MARVEL_HIT_NONE)
        return false; /* no fabricated player reinforcement/other alternate state */
    if (!read(r,result,&v)) return false;
    if (v.fsm_changed&&v.has_grab_target&&(!o->player_stop_grab_after_change||
        !o->player_stop_grab_after_change(o->ctx))) return false;
    return true;
}
static bool process_bug(MarvelStockReceiver *r,uintptr_t result,MarvelStockReceiverView v,
                        const MarvelStockGeneratedDamage *d,const MarvelOrdinaryHitResult *hit)
{
    const MarvelStockReceiverOps *o=&r->ops;
    if (hit->kind==MARVEL_HIT_NORMAL||hit->kind==MARVEL_HIT_KNOCKDOWN||hit->kind==MARVEL_HIT_ARMOR) {
        if (!o->bug_interrupt_spawn||!o->bug_interrupt_spawn(o->ctx)) return false;
        if (hit->kind!=MARVEL_HIT_ARMOR&&(!o->bug_hit_achievements||!o->bug_hit_achievements(o->ctx,result)))
            return false;
        if (hit->kind==MARVEL_HIT_KNOCKDOWN&&hit->victim_just_died&&
            (!o->bug_defeat_achievements||!o->bug_defeat_achievements(o->ctx,result))) return false;
        if (!read(r,result,&v)) return false;
    }
    if (hit->kind==MARVEL_HIT_NORMAL) {
        if (v.state==17)
            return o->start_bug_normal_hit_in_state17&&o->start_bug_normal_hit_in_state17(o->ctx,result);
        if ((!v.on_ground&&!v.flying&&r->quick->post_recovery_ignore<=0.0f)||v.in_knockdown) {
            if (!target_change(r,13,result,hit)) return false;
        } else {
            bool done;
            if (!stagger_if_needed(r,result,v,d,&done)) return false;
            if (done) return true;
            if (!target_change(r,11,result,hit)) return false;
        }
    } else if (hit->kind==MARVEL_HIT_KNOCKDOWN) {
        if (v.state==25) return false; /* genuine thrown-motion branches outside scope */
        if (v.is_ko) {
            if ((!v.in_ko_state||v.bug_can_reenter_ko)&&
                !target_change(r,v.bug_kd_on_ko?13u:15u,result,hit)) return false;
        } else if (!target_change(r,13,result,hit)) return false;
    } else if (hit->kind==MARVEL_HIT_ARMOR||hit->kind==MARVEL_HIT_REINFORCED_BREAK) {
        if (!o->instant_nonfatal_armor_reaction||
            !o->instant_nonfatal_armor_reaction(o->ctx,(unsigned)hit->kind,result))
            return false;
    } else if (hit->kind!=MARVEL_HIT_NONE) return false;
    return o->bug_register_grudge_hit&&o->bug_register_grudge_hit(o->ctx);
}

static int32_t delta(int32_t a,int32_t b)
{
    const uint32_t bits=(uint32_t)a-(uint32_t)b;
    return bits<=INT32_MAX?(int32_t)bits:INT32_MIN+(int32_t)(bits-UINT32_C(0x80000000));
}
static bool publish_result(MarvelStockReceiver *r,uintptr_t result, const MarvelStockGeneratedDamage *d,
                           const MarvelOrdinaryHitResult *hit,int32_t hp_before,int32_t reinforced_before)
{
    const MarvelStockReceiverOps *o=&r->ops;
    if (!o->set_pending_result||!o->set_pending_result(o->ctx,result)) return false;
    MarvelStockAttackExtra extra={
        .hp_lost=delta(hp_before,r->health->hp),
        .reinforced_hp_lost=delta(reinforced_before,r->health->reinforced_hp)
    };
    MarvelStockReceiverView v={0};
    if (r->kind==MARVEL_RECEIVER_GARBAGE_002) {
        /* Breakable.ProcessAttackResult overrides without base Character:
         * same pending result, and synchronous PreDeath may emit #11 here.
         * Its authored nonlethal reaction path is owned by this same prop
         * FSM receipt, distinct from Enemy challenge/achievement hooks. */
        if (!marvel_stock_receiver_fsm_garbage_result(r->reaction_fsm,result,hit)) return false;
    } else {
        if (!o->apply_character_base_result||!o->apply_character_base_result(o->ctx,result)||
            !read(r,result,&v)) return false;
        if (r->kind==MARVEL_RECEIVER_PLAYER) {
            if (!process_player(r,result,v,d,hit)) return false;
        } else if (!process_bug(r,result,v,d,hit)) return false;
    }
    /* Before reaction: old/current deltas. After possibly stateful reaction:
     * actual live HP, dead, pose and flip. #33 is NOT a success predicate.
     * One event is emitted for a denied numeric Hurt with default kind1. */
    if (!o->read_extra_live||
        !o->read_extra_live(o->ctx,&extra.hp,&extra.is_dead,&extra.position,&extra.flipped)) return false;
    return o->send_local_33&&o->send_local_33(o->ctx,result,extra,false,false);
}

bool marvel_stock_receiver_internal_hurt(MarvelStockReceiver *r,uintptr_t cast,uintptr_t result,
                                         bool instant_ko)
{
    MarvelStockReceiverView v={0};
    MarvelStockDamageNumbers num;
    const MarvelStockGeneratedDamage *d=NULL;
    if (!inputs(r,cast,result,&v,&d,&num)||
        (r->kind==MARVEL_RECEIVER_PLAYER)!=r->health->player_health_slot)
        return false;
    const MarvelStockReceiverOps *o=&r->ops;
    const int32_t hp_start=r->health->hp,reinforced_start=r->health->reinforced_hp;
    const MarvelStockHurtIngress ingress={
        .numbers=num,.has_armor_no_ko=v.has_armor_no_ko,.current_attack_effect_is_3=v.attack_effect_is_3,
        .can_be_armored=v.can_be_armored,.insta_kill_vulnerability=instant_ko
    };
    MarvelStockHurtPrepared p;
    if (!marvel_stock_hurt_prepare(r->health,ingress,&p)) return false;
    const bool private_clone=p.hide_attack_result_value||
        ((v.has_armor_no_ko||v.attack_effect_is_3)&&v.can_be_armored&&
         (float)hp_start<=p.original_effective_damage.damage);
    if (p.hide_attack_result_value&&(!o->set_original_hide_value||
        !o->set_original_hide_value(o->ctx,cast))) return false;
    /* The cooked rule binder retains the actual typed AttackList row in
     * DamageInfoEx.Attack, not the cast instance address or a guessed type. */
    const MarvelCookedAttackRow *authored=d->attack;
    MarvelStockHurtHealthOutcome health;
    if (r->kind==MARVEL_RECEIVER_PLAYER) {
        MarvelStockPlayerHurtOps player=r->player;
        player.attack_energy_drain=authored->energy_drain;
        if (!marvel_stock_player_hurt(r->health,&p,d->properties,&player,&health)) return false;
    } else {
        MarvelStockEnemyHurtOps npc=r->npc;
        npc.has_direct_player_owner=d->owner_properties==MARVEL_DAMAGE_DIRECT_PLAYER;
        npc.player_attack_stats=authored->kind==MARVEL_ATTACK_PLAYER;
        npc.attack_energy_cost=npc.player_attack_stats?authored->tail.player.energy:0;
        npc.hero_swap_attack=d->was_hero_swap_attack;
        if (r->kind==MARVEL_RECEIVER_BUG) {
            /* This native virtual helper emits a fresh-death challenge #34
             * immediately after RewardPlayerKO, before result stamping. */
            if (!marvel_stock_enemy_hurt(r->health,&p,d->properties,&npc,&health)) return false;
        } else if (!garbage_hurt(r,&p,d->properties,&npc,&health)) return false;
    }
    if (!read(r,result,&v)) return false;
    const MarvelOrdinaryHitData driver={
        .effective=p.original_effective_damage.damage,.freeze_seconds=d->freeze_duration,
        .hurt_seconds=d->hurt_duration,.shove_speed=d->pushback.speed,
        .shove_decel=d->pushback.deceleration,.normal=v.normal,.reaction_bits=d->reaction,
        .admitted=true,.authority=v.authority,.has_unhandled_damage_rules=v.unsupported_rule,
        .grounded=v.on_ground,.can_die=v.can_die,.currently_ko_state=v.in_ko_state,
        .currently_armored=v.currently_armored,.can_knockdown=v.can_knockdown,
        .can_ko_damage=d->type->can_ko,.damage_type_does_knockdown=d->type->does_knockdown,
        .damage_info_knockdown=d->is_knockdown,.knockdown_threshold=v.knockdown_threshold
    };
    MarvelOrdinaryHitResult hit;
    if (!marvel_hurt_classify(r->quick,driver,r->health->hp,&health,&hit)) return false;
    /* InternalHurt emits these two flags even on the denied numeric branch. */
    hit.was_on_ground=v.on_ground;
    hit.victim_just_died=v.can_die&&hp_start>0&&r->health->hp<=0;
    if (hit.used_player_fallback_kd) {
        const MarvelCookedKnockdownType *f=marvel_cooked_knockdown_named(r->rules,
            r->rules->globals.player_fallback_knockdown_id[1]);
        if (!f||!o->set_rapid_hit_launch||!o->set_rapid_hit_launch(o->ctx,cast,private_clone,f)) return false;
    }
    if (!o->stamp_numeric_result||!o->stamp_numeric_result(o->ctx,result,&hit)) return false;
    return publish_result(r,result,d,&hit,hp_start,reinforced_start);
}
