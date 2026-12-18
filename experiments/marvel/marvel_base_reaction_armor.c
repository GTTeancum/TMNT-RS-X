#include "marvel_base_reaction_armor.h"

MarvelBaseReactionArmorResult marvel_base_reaction_armor(MarvelBaseReactionArmorRoute route,
    const MarvelBaseReactionArmorView *v,bool *armored)
{
    if(route==MARVEL_BASE_ARMOR_NOT_SELECTED) return MARVEL_BASE_ARMOR_IGNORED;
    if(route!=MARVEL_BASE_ARMOR_VERIFIED_CHARACTER_QUERY) return MARVEL_BASE_ARMOR_UNSUPPORTED;
    if(!v||!armored) return MARVEL_BASE_ARMOR_UNAVAILABLE;

    bool attack_armor=false;
    /* Source CanBeArmored gates the contribution of the current attack
     * only. Recovery on a non-Player does not take this bypass. */
    if(!(v->is_source_player&&v->is_attack_recovery)) {
        if(v->current_attack==MARVEL_ARMOR_ATTACK_PRESENT) {
            if(!v->current_effect) return MARVEL_BASE_ARMOR_UNAVAILABLE;
            attack_armor=v->current_effect->gives_attack_armor;
        } else if(v->current_attack!=MARVEL_ARMOR_ATTACK_ABSENT) {
            return MARVEL_BASE_ARMOR_UNAVAILABLE;
        }
    }

    const bool ordinary=v->permanent_armor||v->actor_armor||v->actor_no_ko_armor||attack_armor;
    *armored=(ordinary&&v->attack_armor_latch)||v->reinforced_armor_hp>0;
    return MARVEL_BASE_ARMOR_OK;
}
