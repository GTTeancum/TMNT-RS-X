/* Integration excerpt only. Include after native combat/character and the
 * Marvel event API, in an opted-in product producer translation unit. This
 * file doesn't bind listeners or replace TMNT's existing Challenge path. */

typedef bool (*MarvelObjectiveAttackKey)(void *,const AttackStats *,MarvelCookedGuid *);

/* Marvel AttackResultEx.DidDamage is base Hurt or extension Knockdown/Juggle.
 * Do not reuse TMNT's wider attackResultDidDamage, or test raw HP change. */
static inline bool marvel_objective_local_damage_event(const AttackResult *r,
    MarvelObjectiveAttackKey key,void *ctx,MarvelObjectiveEvent *out)
{
    if(!out||!r||!r->valid||!r->victim) return false;
    MarvelObjectiveEvent v={.kind=MARVEL_OBJECTIVE_DAMAGE_RESULT,.victim=r->victim,
        .did_damage=r->result==RESULT_HURT||r->result==RESULT_KNOCKDOWN||r->result==RESULT_JUGGLE};
    if(r->damage.valid) {
        v.attacker_or_thrower=r->damage.owner;
        v.has_damage_instance=true;
        v.damage_instance=r->damage.attackId;
        if(r->damage.attack) {
            if(!key||!key(ctx,r->damage.attack,&v.attack_stats_id)) return false;
            v.has_attack_stats=true;
        }
    }
    *out=v;
    return true;
}

/* The resolved owner is from the original defeat producer, after reward:
 * direct player, deflecting player / projectile owner, or synchronized
 * thrown-enemy reaction player, not the raw DamageInfo owner. */
static inline bool marvel_objective_defeat_event(const SceneObject *victim,
    const SceneObject *resolved_owner,const DamageInfo *d,MarvelObjectiveAttackKey key,
    void *ctx,MarvelObjectiveEvent *out)
{
    if(!out||!victim||!d||!d->valid) return false;
    MarvelObjectiveEvent v={.kind=MARVEL_OBJECTIVE_ENEMY_DEFEATED,.victim=victim,
        .attacker_or_thrower=resolved_owner};
    if(d->attack) {
        if(!key||!key(ctx,d->attack,&v.attack_stats_id)) return false;
        v.has_attack_stats=true;
    }
    *out=v;
    return true;
}

/* Caller needs the real pit issuer with thrown/knockdown check before KO. */
static inline MarvelObjectiveEvent marvel_objective_native_pit_event(const Character *victim)
{
    return (MarvelObjectiveEvent){.kind=MARVEL_OBJECTIVE_TOSSED_ENEMY_IN_PIT,
        .victim=&victim->obj,.attacker_or_thrower=victim->lastAttacker};
}

/* Caller needs Death constructor after death-sound dispatch, not PreDeath. */
static inline MarvelObjectiveEvent marvel_objective_native_breakable_death(const Character *victim)
{
    return (MarvelObjectiveEvent){.kind=MARVEL_OBJECTIVE_BREAKABLE_DEATH,.victim=&victim->obj};
}

/* Caller needs the real authority Stage room-exit issuer; the downstream
 * active_room_path callback must see the OLD room. */
static inline MarvelObjectiveTriggerEvent marvel_objective_native_room_exit(void)
{
    return (MarvelObjectiveTriggerEvent){.kind=MARVEL_OBJECTIVE_ROOM_EXIT_ISSUED};
}

/* Only for a genuine already-determined product result, after base work.
 * TMNT null-payload MSG_LEVEL_COMPLETE is not an input to this constructor. */
static inline MarvelObjectiveTriggerEvent marvel_objective_native_mission_result(bool mission_clear)
{
    return (MarvelObjectiveTriggerEvent){.kind=MARVEL_OBJECTIVE_REAL_LEVEL_RESULT,
        .has_mission_clear=true,.mission_clear=mission_clear};
}

/* No drone or breakable-spawner constructors here. Native producers for their
 * actual authority/callback edges are unavailable in the current TMNT core. */
