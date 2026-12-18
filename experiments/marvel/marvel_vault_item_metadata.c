#include "marvel_vault_item_metadata.h"

#include <string.h>

enum { FORCE, ID, KIND, NAME, CHARACTER_ID, PALETTE_ID, DESCRIPTION, TITLE, FIELDS };

bool marvel_vault_item_metadata_field(
    MarvelVaultItemMetadataStage *s, const MarvelCookedGlobalField *f)
{
    if (!s || !f || !f->owner || !f->name)
        return false;
    if (!f->list) {
        if (strcmp(f->owner, "GameSettings") || strcmp(f->name, "CosmicVaultItems"))
            return true;
        if (f->kind != MARVEL_GLOBAL_LIST_COUNT || s->count_seen ||
            f->u.count > s->capacity || (f->u.count && !s->rows))
            return false;
        s->count_seen = true;
        s->expected = f->u.count;
        return true;
    }
    if (strcmp(f->list, "CosmicVaultItems"))
        return true;

    static const char *const names[FIELDS] = {
        "ForcedID", "ID", "ItemType", "Name", "UnlockedPaletteCharacter",
        "UnlockedPaletteID", "VaultDescription", "VaultTitle"
    };
    static const MarvelCookedGlobalKind kinds[FIELDS] = {
        MARVEL_GLOBAL_I32, MARVEL_GLOBAL_GUID, MARVEL_GLOBAL_I32,
        MARVEL_GLOBAL_STRING, MARVEL_GLOBAL_STRING, MARVEL_GLOBAL_STRING,
        MARVEL_GLOBAL_STRING, MARVEL_GLOBAL_STRING
    };
    const size_t field = s->field_index;
    if (!s->count_seen || strcmp(f->owner, "CosmicVaultItem") ||
        s->rows_read >= s->expected || f->index != s->rows_read ||
        field >= FIELDS || strcmp(f->name, names[field]) ||
        f->kind != kinds[field] || f->width != 1)
        return false;

    /* The existing reader checks the exact typed nested ID wire tags. */
    MarvelVaultItemMetadata *row = &s->rows[s->rows_read];
    switch (field) {
        case FORCE: row->forced_id = f->u.ints[0]; break;
        case ID: row->id = f->u.guid[0]; break;
        case KIND: row->item_type = f->u.ints[0]; break;
        case NAME: row->name = f->u.text[0]; break;
        case CHARACTER_ID: row->palette_character_id = f->u.text[0]; break;
        case PALETTE_ID: row->palette_id = f->u.text[0]; break;
        case DESCRIPTION: row->description_loc_id = f->u.text[0]; break;
        case TITLE: row->title_loc_id = f->u.text[0]; break;
        default: return false;
    }
    if (++s->field_index == FIELDS) {
        s->field_index = 0;
        ++s->rows_read;
    }
    return true;
}

bool marvel_vault_item_metadata_finish(
    const MarvelVaultItemMetadataStage *s, MarvelCookedGameSettingsResult eof,
    const MarvelVaultItemMetadata **rows, size_t *count)
{
    if (!s || !rows || !count || eof != MARVEL_GAME_SETTINGS_OK ||
        !s->count_seen || s->field_index || s->rows_read != s->expected)
        return false;
    *rows = s->rows;
    *count = s->rows_read;
    return true;
}
