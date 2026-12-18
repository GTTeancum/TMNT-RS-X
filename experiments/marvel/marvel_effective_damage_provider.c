#include "marvel_effective_damage_provider.h"

static float authored_difficulty(const MarvelEffectiveSettingsView *settings,int32_t difficulty)
{
    /* Owned DifficultyFloat.Get uses the raw enum and returns zero for
     * outside its three cases, independently of any C validation. */
    switch(difficulty) {
    case 0: return settings->easy;
    case 1: return settings->normal;
    case 2: return settings->hard;
    default: return 0.0f;
    }
}

MarvelEffectiveProviderResult marvel_read_effective_damage(MarvelEffectiveDamageRoute route,
    const void *typed_damage,const void *victim,const MarvelEffectiveDamageOps *o,
    MarvelStockEffectiveDamage *out)
{
    if(route==MARVEL_EFFECTIVE_NOT_SELECTED) return MARVEL_EFFECTIVE_PROVIDER_IGNORED;
    if(route!=MARVEL_EFFECTIVE_VERIFIED_TYPED) return MARVEL_EFFECTIVE_PROVIDER_UNSUPPORTED;
    if(!typed_damage||!victim||!o||!out||!o->read_live_hit||
        !o->classify_victim||!o->read_authored_settings)
        return MARVEL_EFFECTIVE_PROVIDER_UNAVAILABLE;

    MarvelEffectiveHitView hit={0};
    MarvelEffectiveVictim role=MARVEL_EFFECTIVE_VICTIM_UNKNOWN;
    if(!o->read_live_hit(o->ctx,typed_damage,&hit)||!o->classify_victim(o->ctx,victim,&role))
        return MARVEL_EFFECTIVE_PROVIDER_READ_ERROR;
    if(role!=MARVEL_EFFECTIVE_VICTIM_PLAYER&&role!=MARVEL_EFFECTIVE_VICTIM_ENEMY&&
        role!=MARVEL_EFFECTIVE_VICTIM_OTHER_CHARACTER)
        return MARVEL_EFFECTIVE_PROVIDER_UNSUPPORTED;
    /* This adapter accepts only a genuine typed hit, even where the owned
     * numeric leaf wouldn't dereference its type on the current victim. */
    if(!hit.effective_type) return MARVEL_EFFECTIVE_PROVIDER_UNAVAILABLE;

    MarvelStockDamageNumbers n={0};
    n.damage=hit.damage;
    n.player_damage_override=hit.player_override;
    n.use_player_damage_override=hit.has_player_override;
    n.target_is_player=role==MARVEL_EFFECTIVE_VICTIM_PLAYER;
    n.target_is_enemy=role==MARVEL_EFFECTIVE_VICTIM_ENEMY;
    if(n.target_is_enemy) {
        if(!o->read_type_elemental||!o->read_enemy_masks||!o->read_enemy_staggered)
            return MARVEL_EFFECTIVE_PROVIDER_UNAVAILABLE;
        if(!o->read_type_elemental(o->ctx,hit.effective_type,&n.actual_damage_element)||
            !o->read_enemy_masks(o->ctx,victim,&n.enemy_weakness,&n.enemy_resistance)||
            !o->read_enemy_staggered(o->ctx,victim,&n.target_staggered))
            return MARVEL_EFFECTIVE_PROVIDER_READ_ERROR;
    }
    /* For the pinned owned schema, Player inherits base false stagger
     * and its nonvirtual ImmuneToCritical getter is literal false. */
    if(hit.raw_owner) {
        if(!o->read_raw_owner_player_bonus) return MARVEL_EFFECTIVE_PROVIDER_UNAVAILABLE;
        if(!o->read_raw_owner_player_bonus(o->ctx,hit.raw_owner,&n.owner_is_player,&n.owner_teamup_bonus))
            return MARVEL_EFFECTIVE_PROVIDER_READ_ERROR;
    }
    MarvelEffectiveSettingsView settings={0};
    if(!o->read_authored_settings(o->ctx,&settings)) return MARVEL_EFFECTIVE_PROVIDER_READ_ERROR;
    if(n.target_is_player) {
        int32_t difficulty;
        if(!o->read_difficulty) return MARVEL_EFFECTIVE_PROVIDER_UNAVAILABLE;
        if(!o->read_difficulty(o->ctx,&difficulty)) return MARVEL_EFFECTIVE_PROVIDER_READ_ERROR;
        n.normal_player_difficulty_multiplier=authored_difficulty(&settings,difficulty);
    }
    n.critical_multiplier=settings.critical;
    n.resist_multiplier=settings.resist;

    MarvelStockEffectiveDamage result;
    if(!marvel_stock_effective_damage(n,&result)) return MARVEL_EFFECTIVE_PROVIDER_UNSUPPORTED;
    *out=result;
    return MARVEL_EFFECTIVE_PROVIDER_OK;
}
