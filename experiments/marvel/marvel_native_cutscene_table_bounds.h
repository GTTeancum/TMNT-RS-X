#ifndef MARVEL_NATIVE_CUTSCENE_TABLE_BOUNDS_H
#define MARVEL_NATIVE_CUTSCENE_TABLE_BOUNDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "level_format.h"

/*
 * Only the five native cutscene-table byte spans. The decoded buffer must
 * really cover decoded_size bytes. h must be a separately safely read and
 * decoded native header supplied by the caller; this function neither reads
 * input header bytes nor proves h belongs to the buffer.
 *
 * On true, each table fits individually and its starting address meets the
 * native row alignment. This says nothing about table overlap, contents,
 * object/room/cast/action indexes, identity, allocations, or admission.
 * The function does not produce pointers to rows or dereference any rows.
 */
static inline bool marvel_cutscene_table_fits(
    const unsigned char *decoded, size_t decoded_size, size_t header_extent,
    uint32_t offset, uint32_t count, size_t row_size, size_t row_alignment)
{
    if (!decoded || header_extent > decoded_size ||
        row_size == 0 || row_alignment == 0 ||
        (uintmax_t)offset > (uintmax_t)decoded_size)
        return false;

    const size_t start = (size_t)offset;
    if (start < header_extent ||
        (uintmax_t)count > (uintmax_t)((decoded_size - start) / row_size))
        return false;

    /* At most one past the actual buffer. Never dereferenced. */
    return (uintptr_t)(decoded + start) % row_alignment == 0;
}

static inline bool marvel_cutscene_table_spans_in_bounds(
    const void *decoded, size_t decoded_size, const LvlHeader *h)
{
    /* Header reservation of the existing v16 LVL packer, not sizeof(LvlHeader). */
    const size_t header_extent = 96u * 4u;
    const unsigned char *bytes = decoded;
    if (!bytes || decoded_size < header_extent || !h ||
        h->magic != LVL_MAGIC || LVL_VERSION != 16u || h->version != 16u)
        return false;

    return marvel_cutscene_table_fits(
               bytes, decoded_size, header_extent,
               h->cutscenePlayersOffset, h->cutscenePlayerCount,
               sizeof(LvlCutscenePlayer), _Alignof(LvlCutscenePlayer)) &&
           marvel_cutscene_table_fits(
               bytes, decoded_size, header_extent,
               h->cutscenesOffset, h->cutsceneCount,
               sizeof(LvlCutscene), _Alignof(LvlCutscene)) &&
           marvel_cutscene_table_fits(
               bytes, decoded_size, header_extent,
               h->cutsceneCastsOffset, h->cutsceneCastCount,
               sizeof(LvlCutsceneCast), _Alignof(LvlCutsceneCast)) &&
           marvel_cutscene_table_fits(
               bytes, decoded_size, header_extent,
               h->cutsceneActionsOffset, h->cutsceneActionCount,
               sizeof(LvlCutsceneAction), _Alignof(LvlCutsceneAction)) &&
           marvel_cutscene_table_fits(
               bytes, decoded_size, header_extent,
               h->cutsceneVOsOffset, h->cutsceneVOCount,
               sizeof(LvlCutsceneVO), _Alignof(LvlCutsceneVO));
}

#endif
