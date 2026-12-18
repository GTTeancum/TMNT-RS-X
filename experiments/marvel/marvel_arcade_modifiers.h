#ifndef MARVEL_ARCADE_MODIFIERS_H
#define MARVEL_ARCADE_MODIFIERS_H

#include "marvel_delta_vault.h"

enum { MARVEL_ARCADE_SETTING_COUNT = 11 };

/* Neutral view projected from the complete ordered Vault catalog. The name
 * and GUID come from the same row; no type filter or runtime cooker. */
typedef struct {
    const unsigned char *name_bytes;
    size_t name_length;
    SaveGuid id;
} MarvelArcadeVaultRow;

typedef struct {
    void *owner;
    /* Already admitted real typed local host; true + NULL means no typed
     * profile in the source-safe guarded entry (perform no row updates). */
    bool (*typed_local_host_vault)(void *, const MarvelVaultView **);
    bool (*set_live_row_disabled)(void *, int32_t, bool);
    bool (*get_live_row_value)(void *, int32_t, int32_t *);
    bool (*set_live_row_value)(void *, int32_t, int32_t);
    bool (*apply_switch_animation)(void *, int32_t, bool animate);
    bool (*set_local_profile_value)(void *, int32_t, int32_t);
    bool (*set_edit_dirty)(void *);
} MarvelArcadeModifierOwner;

typedef enum {
    MARVEL_ARCADE_MODIFIERS_NO_TYPED_PROFILE = 0,
    MARVEL_ARCADE_MODIFIERS_APPLIED,
    MARVEL_ARCADE_MODIFIERS_UNAVAILABLE,
    MARVEL_ARCADE_MODIFIERS_INCOMPLETE
} MarvelArcadeModifiersResult;

/* Catalog supplied by actual complete ordered typed source, not local path
 * or sorted row estimates. True with no match means unlocked in stock, but
 * only when called over an actual typed save. */
bool marvel_arcade_modifier_unlocked(
    const MarvelArcadeVaultRow *, size_t, const MarvelVaultView *,
    int32_t setting, bool cheat_unlock_vault, bool *);

MarvelArcadeModifiersResult marvel_arcade_refresh_modifier_access(
    const MarvelArcadeVaultRow *, size_t, const MarvelArcadeModifierOwner *,
    bool cheat_unlock_vault);

/* Call after the shared dipswitch owner applies the user's admitted edit
 * to the real changed typed row. Applies conflict and dirty latch only. */
MarvelArcadeModifiersResult marvel_arcade_modifier_row_changed(
    const MarvelArcadeModifierOwner *, int32_t changed_setting);

#endif
