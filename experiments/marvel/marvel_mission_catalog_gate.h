#ifndef MARVEL_MISSION_CATALOG_GATE_H
#define MARVEL_MISSION_CATALOG_GATE_H
#include "marvel_mission_gate.h"

/* Actual records from the product's authored catalog after StageList.Setup
 * has removed debug-only entries. The existing loader/save owner supplies
 * immutable strings and real stage handles for this catalog generation. */
typedef struct MarvelMissionCatalogRow {
    uint64_t handle;
    const char *name;
    const char *raw_prerequisites;
    int32_t authored_index;
} MarvelMissionCatalogRow;

typedef struct MarvelMissionGateCatalog {
    const MarvelMissionCatalogRow *rows;
    size_t count;
    void *save;
    bool (*completion_count)(void *,const char *,int32_t *);
} MarvelMissionGateCatalog;

/* Attach the managed StageData/StageID lookup semantics to the existing
 * stage picker. Does not own menu selection, save state or stage lifetime. */
bool marvel_mission_gate_bind_catalog(MarvelMissionGateCatalog *,MarvelMissionGateOps *);

#endif
