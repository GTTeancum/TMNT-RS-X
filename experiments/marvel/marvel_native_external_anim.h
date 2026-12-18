#ifndef MARVEL_NATIVE_EXTERNAL_ANIM_H
#define MARVEL_NATIVE_EXTERNAL_ANIM_H

#include "animdata.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint64_t asset_identity;   /* actual verified global content key */
    uint64_t owner_generation; /* provider's real active content lifetime */
} MarvelExternalAnimLease;

typedef struct {
    void *ctx;
    /* Resolves an already-retained live global lease to its actual parsed,
       stable data-only AnimSet. No ownership moves into the native cache. */
    bool (*borrow_live)(void *, MarvelExternalAnimLease, const AnimSet **);
} MarvelExternalAnimProvider;

/* Obtain a source AnimSet for real player initialization, not a SheetSet view.
   Normal characterActor calls native sheetSet with that same pointer. */
bool marvelNativeBorrowExternalActorAnim(const MarvelExternalAnimProvider *,
                                        MarvelExternalAnimLease, const AnimSet **);

/* Narrow read-only evidence: no current native sheet cache key/memo uses data.
   Does not certify that every actor, frame, borrower or GPU user has stopped. */
bool marvelNativeExternalAnimHasNoCachedSheetViews(const AnimSet *data);

#endif
