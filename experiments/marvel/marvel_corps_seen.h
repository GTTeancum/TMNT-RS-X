#ifndef MARVEL_CORPS_SEEN_H
#define MARVEL_CORPS_SEEN_H

#include "marvel_delta_vault.h"

typedef struct {
    void *owner;
    bool (*contains)(void *, const SaveGuid *, bool *);
    bool (*append)(void *, const SaveGuid *);
    bool (*request_save)(void *);
} MarvelCorpsSave;

/* Authored typed CorpsFiles IDs in stored order; separate from the Vault
 * purchase GUIDs. Call only with validated product metadata. */
typedef struct {
    const SaveGuid *ids;
    size_t count;
} MarvelCorpsCatalog;

typedef enum {
    MARVEL_CORPS_SEEN_UNAVAILABLE = 0,
    MARVEL_CORPS_SEEN_ALREADY,
    MARVEL_CORPS_SEEN_NOT_AUTHORED,
    MARVEL_CORPS_SEEN_APPENDED
} MarvelCorpsSeenWrite;

/* SaveGame.SetCorpsFileSeen (also the original read/import's setter). It
 * changes only the seen ledger, and never requests a save itself. */
MarvelCorpsSeenWrite marvel_corps_mark_seen(const MarvelCorpsCatalog *,
                                          const MarvelCorpsSave *, const SaveGuid *);

/* The selected row provides its own file ID and distinct unlocking Vault ID.
 * Called after the existing UI owner starts the selected-row animation.
 * Status reads the cached menu save; updates the actual current host save.
 * Null cached or host save is the corresponding source no-action branch. */
bool marvel_corps_on_selected(const MarvelCorpsCatalog *, const MarvelCorpsSave *cached,
                              const MarvelVaultView *cached_vault, const MarvelCorpsSave *host,
                              const SaveGuid *file_id, const SaveGuid *unlocking_item_id,
                              bool cheat_unlock_vault);
#endif
