#ifndef MARVEL_CORPS_CATALOG_PROJECT_H
#define MARVEL_CORPS_CATALOG_PROJECT_H

#include "cooked_game_settings.h"
#include "marvel_corps_seen.h"

/* Private prep-side typed visitor; caller owns arrays until the emitted
 * product records are consumed. The runtime never sees cooked settings. */
typedef struct {
    SaveGuid *ids, *unlocking_vault_ids;
    size_t capacity, expected, seen_ids, seen_unlocks;
    bool declared;
} MarvelCorpsCatalogStage;

bool marvel_corps_catalog_field(MarvelCorpsCatalogStage *, const MarvelCookedGlobalField *);
bool marvel_corps_catalog_finish(const MarvelCorpsCatalogStage *, MarvelCookedGameSettingsResult,
                                MarvelCorpsCatalog *, const SaveGuid **unlocking_vault_ids);
#endif
