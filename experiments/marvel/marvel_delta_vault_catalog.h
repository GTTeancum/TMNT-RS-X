#ifndef MARVEL_DELTA_VAULT_CATALOG_H
#define MARVEL_DELTA_VAULT_CATALOG_H
#include "cooked_game_settings.h"
#include "marvel_delta_vault.h"

/* A sink for three authored lists, chained from the existing typed export
 * or importer. Neither a new binary reader nor a game content file. */
typedef struct MarvelVaultCatalogStage {
    const char **pickups;
    SaveGuid *items;
    int32_t *rewards,*rank_xp;
    char *strings;
    size_t pickup_max,item_max,reward_max,strings_max;
    size_t bytes_used,want[3],seen[3],rank_xp_seen;
    bool count_seen[3];
} MarvelVaultCatalogStage;
bool marvel_vault_catalog_field(MarvelVaultCatalogStage *,const MarvelCookedGlobalField *);
bool marvel_vault_catalog_finish(const MarvelVaultCatalogStage *,MarvelCookedGameSettingsResult,
                                 MarvelVaultCatalog *);
#endif
