#include "stock_actor_cleanup.h"

static bool apply(const MarvelStockActorCleanupOps *o,MarvelStage01Id id,
                  const MarvelCleanupStep *list,size_t n)
{
    for(size_t i=0;i<n;++i)
        if(!o->apply(o->ctx,id,list[i])) return false;
    return true;
}

static bool optional(const MarvelStockActorCleanupOps *o,MarvelStage01Id id,MarvelCleanupOptional source,
                     const MarvelCleanupStep *list,size_t n)
{
    bool have;
    return o->observe(o->ctx,id,source,&have)&&(!have||apply(o,id,list,n));
}

#define STEPS(...) ((const MarvelCleanupStep[]){__VA_ARGS__}), \
                   (sizeof((const MarvelCleanupStep[]){__VA_ARGS__})/sizeof(MarvelCleanupStep))
#define DO(...) apply(o,id,STEPS(__VA_ARGS__))
#define IF_HAVE(field,...) optional(o,id,field,STEPS(__VA_ARGS__))

bool marvel_stock_game_object_disposed_base(const MarvelStockActorCleanupOps *o,MarvelStage01Id id,
                                            bool disposed)
{
    return o&&o->apply&&o->store_disposed&&o->store_disposed(o->ctx,id,disposed)&&
           (!disposed||DO(MARVEL_CLEAN_UNLINK_MESSAGES,MARVEL_CLEAN_SCENE_NULL,
                          MARVEL_CLEAN_CREATOR_NULL,MARVEL_CLEAN_RECORD_LOCAL_DISPOSAL_TIME));
}

static bool go(const MarvelStockActorCleanupOps *o,MarvelStage01Id id)
{
    return DO(MARVEL_CLEAN_UNLINK_MESSAGES,MARVEL_CLEAN_CLEAR_SERIALIZED_DATA,
              MARVEL_CLEAN_INITIALIZED_FALSE,MARVEL_CLEAN_CREATOR_NULL)&&
           o->set_disposed_virtual(o->ctx,id,true)&&DO(MARVEL_CLEAN_LINK_NULL);
}

static bool animated(const MarvelStockActorCleanupOps *o,MarvelStage01Id id)
{
    return DO(MARVEL_CLEAN_ANIMATOR_UNINIT)&&go(o,id);
}

static bool actor(const MarvelStockActorCleanupOps *o,MarvelStage01Id id)
{
    bool body;
    if(!animated(o,id)||!DO(MARVEL_CLEAN_ACTOR_FSM_UNINIT)||
       !o->observe(o->ctx,id,MARVEL_CLEAN_BODY,&body)) return false;
    return !body||(IF_HAVE(MARVEL_CLEAN_ACTIVE_SCENE,MARVEL_CLEAN_INVALIDATE_BODY)&&
                   DO(MARVEL_CLEAN_BODY_OWNER_NULL,MARVEL_CLEAN_BODY_REF_NULL));
}

static bool character(const MarvelStockActorCleanupOps *o,MarvelStage01Id id)
{
    return DO(MARVEL_CLEAN_COMPONENTS_UNINIT_IN_ORDER)&&
           IF_HAVE(MARVEL_CLEAN_OVERLAY,MARVEL_CLEAN_REMOVE_OVERLAY,MARVEL_CLEAN_OVERLAY_NULL)&&
           DO(MARVEL_CLEAN_SHADOW_UNINIT)&&
           IF_HAVE(MARVEL_CLEAN_EQUIPMENT_SHADOW,MARVEL_CLEAN_EQUIPMENT_SHADOW_UNINIT)&&
           IF_HAVE(MARVEL_CLEAN_FLASH,MARVEL_CLEAN_FLASH_UNINIT)&&
           IF_HAVE(MARVEL_CLEAN_EQUIPMENT_OVERLAY,MARVEL_CLEAN_EQUIPMENT_OVERLAY_UNINIT)&&
           DO(MARVEL_CLEAN_GRAB_TARGET_NULL)&&actor(o,id);
}

static bool npc(const MarvelStockActorCleanupOps *o,MarvelStage01Id id)
{
    return character(o,id)&&DO(MARVEL_CLEAN_DEATH_EFFECT_NULL);
}

bool marvel_stock_actor_uninit_as(const MarvelStockActorCleanupOps *o,MarvelStage01Id id,
                                 MarvelCleanupClass actual)
{
    if(!o||!o->apply||!o->observe||!o->set_disposed_virtual) return false;
    switch(actual){
    case MARVEL_CLEAN_GO2D: return go(o,id);
    case MARVEL_CLEAN_ANIMATED: return animated(o,id);
    case MARVEL_CLEAN_ACTOR: return actor(o,id);
    case MARVEL_CLEAN_CHARACTER: return character(o,id);
    case MARVEL_CLEAN_NPC: return npc(o,id);
    case MARVEL_CLEAN_ENEMY:
        return IF_HAVE(MARVEL_CLEAN_ENEMY_CAMERA_BLOCK,MARVEL_CLEAN_NOTIFY_ENEMY_FINISHED_FLYING)&&
               DO(MARVEL_CLEAN_CAMERA_BLOCK_NULL,MARVEL_CLEAN_REMOVE_MOVEMENT_COMPONENT,
                  MARVEL_CLEAN_MOVEMENT_NULL)&&npc(o,id)&&
               DO(MARVEL_CLEAN_REMOVE_ATTACK_LIST_USER,MARVEL_CLEAN_REMOVE_SPAWN_LIST_USER,
                  MARVEL_CLEAN_CLEAR_MELEE_SOURCES_IN_ORDER,MARVEL_CLEAN_CLEAR_RANGED_SOURCES_IN_ORDER,
                  MARVEL_CLEAN_ENEMY_SPAWNER_NULL,MARVEL_CLEAN_SPAWN_FSM_UNINIT);
    case MARVEL_CLEAN_BREAKABLE:
        return npc(o,id)&&DO(MARVEL_CLEAN_POST_DEATH_FX_NULL,MARVEL_CLEAN_BREAKABLE_SPAWNER_NULL);
    case MARVEL_CLEAN_PLAYER:
        return character(o,id)&&
               DO(MARVEL_CLEAN_DAMAGE_HEALTH_STAT_NULL,MARVEL_CLEAN_SPECIAL_HUD_ANIM_UNINIT,
                  MARVEL_CLEAN_SPAWN_ID_ANIM_UNINIT,MARVEL_CLEAN_SWAP_OUT_ANIM_UNINIT,
                  MARVEL_CLEAN_SWAP_IN_ANIM_UNINIT)&&
               IF_HAVE(MARVEL_CLEAN_GRAB_HUD,MARVEL_CLEAN_GRAB_HUD_UNINIT,MARVEL_CLEAN_GRAB_HUD_NULL)&&
               IF_HAVE(MARVEL_CLEAN_ACTIVE_CAMERA,MARVEL_CLEAN_CAMERA_REMOVE_TARGET)&&
               DO(MARVEL_CLEAN_REMOVE_ATTACK_LIST_USER);
    default: return false;
    }
}
#undef IF_HAVE
#undef DO
#undef STEPS
