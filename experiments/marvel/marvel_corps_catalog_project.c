#include "marvel_corps_catalog_project.h"
#include <string.h>

bool marvel_corps_catalog_field(MarvelCorpsCatalogStage *stage, const MarvelCookedGlobalField *field)
{
    if (!stage || !field || !field->owner || !field->name)
        return false;
    if (!field->list) {
        if (strcmp(field->owner, "GameSettings") || strcmp(field->name, "CorpsFiles"))
            return true;
        if (stage->declared || field->kind != MARVEL_GLOBAL_LIST_COUNT ||
            field->u.count > stage->capacity ||
            (field->u.count && (!stage->ids || !stage->unlocking_vault_ids ||
                                  stage->ids == stage->unlocking_vault_ids)))
            return false;
        stage->declared = true;
        stage->expected = field->u.count;
        return true;
    }
    if (strcmp(field->list, "CorpsFiles") || strcmp(field->owner, "CorpsFileInfo"))
        return true;
    const bool file_id = strcmp(field->name, "ID") == 0;
    if (!file_id && strcmp(field->name, "UnlockedByCube"))
        return true;
    if (!stage->declared || field->kind != MARVEL_GLOBAL_GUID || field->index >= stage->expected)
        return false;
    if (file_id) {
        if (field->width != 1 || field->index != stage->seen_ids ||
            stage->seen_ids != stage->seen_unlocks)
            return false;
        memcpy(stage->ids[field->index].b, field->u.guid[0].identity, sizeof stage->ids[0].b);
        ++stage->seen_ids;
    } else {
        if (field->width != 2 || field->index != stage->seen_unlocks ||
            stage->seen_ids != stage->seen_unlocks + 1 ||
            !marvel_cooked_string_equals(field->wire_type, "ParisSerializer.CosmicVaultItemIDReadWriter"))
            return false;
        /* Derived CosmicVaultItemID.set_ID overrides the base read. */
        memcpy(stage->unlocking_vault_ids[field->index].b, field->u.guid[1].identity,
            sizeof stage->unlocking_vault_ids[0].b);
        ++stage->seen_unlocks;
    }
    return true;
}

bool marvel_corps_catalog_finish(const MarvelCorpsCatalogStage *stage, MarvelCookedGameSettingsResult eof,
                                MarvelCorpsCatalog *catalog, const SaveGuid **unlocking_vault_ids)
{
    if (!stage || !catalog || !unlocking_vault_ids || eof != MARVEL_GAME_SETTINGS_OK ||
        !stage->declared || stage->seen_ids != stage->expected || stage->seen_unlocks != stage->expected)
        return false;
    *catalog = (MarvelCorpsCatalog){.ids = stage->ids, .count = stage->expected};
    *unlocking_vault_ids = stage->unlocking_vault_ids;
    return true;
}
