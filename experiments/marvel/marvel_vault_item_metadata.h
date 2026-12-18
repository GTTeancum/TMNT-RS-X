#ifndef MARVEL_VAULT_ITEM_METADATA_H
#define MARVEL_VAULT_ITEM_METADATA_H

#include "cooked_game_settings.h"

typedef struct {
    int32_t forced_id;
    MarvelCookedGuid id;
    int32_t item_type;
    MarvelCookedBytes name;
    MarvelCookedBytes palette_character_id;
    MarvelCookedBytes palette_id;
    MarvelCookedBytes description_loc_id;
    MarvelCookedBytes title_loc_id;
} MarvelVaultItemMetadata;

typedef struct {
    MarvelVaultItemMetadata *rows;
    size_t capacity;
    /* Owner must zero these counters before invoking actual reader. */
    size_t expected, rows_read, field_index;
    bool count_seen;
} MarvelVaultItemMetadataStage;

/* Tee from the same typed GameSettings reader used by the Vault ledger.
 * Rows preserve the original ordinal and raw authored fields, including
 * unknown item kinds/empty LocIDs. Strings lease that reader's input buffer.
 * Full parser EOF and completion required before borrowing this projection.
 * This is neither a new cooker nor a registry of live menu objects. */
bool marvel_vault_item_metadata_field(
    MarvelVaultItemMetadataStage *, const MarvelCookedGlobalField *);
bool marvel_vault_item_metadata_finish(
    const MarvelVaultItemMetadataStage *, MarvelCookedGameSettingsResult,
    const MarvelVaultItemMetadata **, size_t *);

#endif
