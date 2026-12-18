#include "marvel_enemy_attack_emit_ref.h"

#include <string.h>

static bool source_melee_assignable(MarvelCookedAttackClass cls)
{
    return cls==MARVEL_ATTACK_MELEE||cls==MARVEL_ATTACK_ENEMY||cls==MARVEL_ATTACK_PLAYER;
}

bool marvel_enemy_attack_resolve_emitted_ref(const MarvelEnemyAttackEmitOps *enemy_ops,
    const void *level_emitter,const MarvelAttackLineageOps *attack_ops,const void *attack_emitter,
    const MarvelEnemyAttackOccurrence *occ,MarvelEnemyAttackEmitRef *out)
{
    if(!enemy_ops||!enemy_ops->observe_enemy_occurrence_append||!level_emitter||!attack_ops||
       !attack_emitter||!occ||!out||!attack_ops->read_emitted_pack||
       !attack_ops->read_validated_catalog_count||!attack_ops->resolve_final_source||
       !attack_ops->read_source_row||!attack_ops->resolve_emitted_source||
       !attack_ops->read_emitted_row||
       (occ->family!=MARVEL_ENEMY_ATTACK_LIST_MELEE&&occ->family!=MARVEL_ENEMY_ATTACK_LIST_RANGED)||
       occ->settings_ordinal>=occ->list_count||occ->step_ordinal>=occ->step_count)
        return false;
    const MarvelCookedGuid empty={{0}};
    if(!memcmp(occ->final_attack_id.identity,empty.identity,sizeof empty.identity))
        return false;

    MarvelCookedBytes completed={0};
    const void *catalog=NULL;
    size_t object_ordinal,enemy_ordinal,source_count,source_ordinal,attack_ordinal;
    bool unique;
    MarvelAttackLineageKey source={0};
    MarvelAttackEmissionObservation append={0};
    if(!attack_ops->read_emitted_pack(attack_ops->ctx,attack_emitter,&completed,&catalog)||
       !completed.data||!completed.size||!catalog||
       !enemy_ops->observe_enemy_occurrence_append(enemy_ops->ctx,level_emitter,
          attack_emitter,catalog,occ,&object_ordinal,&enemy_ordinal)||
       !attack_ops->read_validated_catalog_count(attack_ops->ctx,catalog,&source_count)||
       !attack_ops->resolve_final_source(attack_ops->ctx,catalog,occ->final_attack_id,
          &source_ordinal,&unique)||!unique||source_ordinal>=source_count||
       !attack_ops->read_source_row(attack_ops->ctx,catalog,source_ordinal,&source)||
       !source_melee_assignable(source.authored_class)||
       memcmp(source.final_id.identity,occ->final_attack_id.identity,sizeof empty.identity)||
       !attack_ops->resolve_emitted_source(attack_ops->ctx,attack_emitter,source_ordinal,
          &attack_ordinal,&unique)||!unique||
       !attack_ops->read_emitted_row(attack_ops->ctx,attack_emitter,attack_ordinal,&append)||
       append.source_ordinal!=source_ordinal||append.emitted_ordinal!=attack_ordinal||
       append.source.authored_class!=source.authored_class||
       memcmp(append.source.final_id.identity,source.final_id.identity,sizeof empty.identity)||
       object_ordinal>INT32_MAX||enemy_ordinal>INT32_MAX||attack_ordinal>INT32_MAX)
        return false;
    *out=(MarvelEnemyAttackEmitRef){object_ordinal,enemy_ordinal,occ->family,
        occ->settings_ordinal,occ->step_ordinal,attack_ordinal};
    return true;
}
