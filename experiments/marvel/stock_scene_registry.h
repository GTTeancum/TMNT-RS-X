#ifndef MARVEL_STOCK_SCENE_REGISTRY_H
#define MARVEL_STOCK_SCENE_REGISTRY_H
#include "cooked_scene_read.h"
#include "stage01_boot.h"

typedef struct MarvelStockRegistrySlot {
    MarvelCookedGuid id;
    MarvelStage01Id actor;
    unsigned state; /* empty, live, or removed */
} MarvelStockRegistrySlot;
typedef struct MarvelStockSceneRegistry {
    MarvelStockRegistrySlot *slots;
    size_t capacity,count;
} MarvelStockSceneRegistry;

/* Authored and issued runtime IDs share the registry. This API handles
 * unique nonzero IDs, same-actor re-register, clear and unregister. A
 * collision requires the real platform GuidHelper/disposed-object path
 * and is rejected here, never assigned an arbitrary synthetic identity. */
bool marvel_stock_scene_registry_reset(MarvelStockSceneRegistry *,MarvelStockRegistrySlot *,size_t);
bool marvel_stock_scene_register(MarvelStockSceneRegistry *,MarvelCookedGuid,MarvelStage01Id);
bool marvel_stock_scene_unregister(MarvelStockSceneRegistry *,MarvelCookedGuid,MarvelStage01Id);
/* GameObjectRegistry.Unregister removes by current GUID only; distinct
 * from the checked external/native bookkeeping helper above. */
bool marvel_stock_scene_unregister_key(MarvelStockSceneRegistry *,MarvelCookedGuid);
bool marvel_stock_scene_lookup(const MarvelStockSceneRegistry *,MarvelCookedGuid,MarvelStage01Id *);
#endif
