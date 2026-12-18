#include "marvel_creator_damage_on_ko.h"

MarvelCreatorKODecision marvel_creator_damage_on_ko_after_enemy_result(
    const MarvelCreatorKOOps *o,MarvelCreatorActor *defeated,int32_t damage_done)
{
    if(!o||!defeated||!o->uses_original_creator_damage_override||
       !o->has_authority||!o->hp||!o->damage_creator_on_ko||!o->creator||
       !o->get_creator_damage_attack||!o->generate_and_apply_boxed_attack||
       !o->uses_original_creator_damage_override(o->ctx,defeated))
        return MARVEL_CREATOR_KO_UNAVAILABLE;
    if(!o->has_authority(o->ctx,defeated)||damage_done<=0||
       o->hp(o->ctx,defeated)>0||!o->damage_creator_on_ko(o->ctx,defeated)||
       !o->creator(o->ctx,defeated))
        return MARVEL_CREATOR_KO_NO_ATTACK;

    /* Match the second live creator read before resolving the attack. The
     * actual authored attack/virtual target must exist, never synthesize. */
    MarvelCreatorActor *target=o->creator(o->ctx,defeated);
    const MarvelCreatorAttack *attack=o->get_creator_damage_attack(o->ctx,defeated);
    if(!target||!attack||!o->generate_and_apply_boxed_attack(
          o->ctx,target,defeated,0,attack,0))
        return MARVEL_CREATOR_KO_UNAVAILABLE;
    return MARVEL_CREATOR_KO_DISPATCHED;
}
