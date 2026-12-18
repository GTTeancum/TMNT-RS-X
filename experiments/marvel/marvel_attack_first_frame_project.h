#ifndef MARVEL_ATTACK_FIRST_FRAME_PROJECT_H
#define MARVEL_ATTACK_FIRST_FRAME_PROJECT_H

#include "marvel_attack_first_frame_records.h"
#include "marvel_extension_project.h"
#include "stock_animation_catalog.h"
#include <string.h>

/* From actual native row/frame emission of the prep-verified packed payload.
 * Caller must retain same trusted source identity and manifest record;
 * this is not a wire structure, nor a caller-asserted identity shortcut. */
typedef struct {
    MarvelCookedBytes packed_source_identity;
    uint64_t packed_manifest_key;
    uint32_t packed_clip_count, packed_frame_count;
    uint32_t authored_clip, native_clip;
    uint32_t authored_frame, native_frame;
    uint32_t packed_frames_in_clip, packed_message_slots;
} MarvelAttackFirstFrameProof;

static inline bool marvel_attack_first_frame_text(MarvelCookedBytes bytes,
    MarvelExtIntern intern, void *ctx, MarvelExtText *out)
{
    *out = (MarvelExtText){0};
    if (!bytes.size) return true;
    return bytes.data && bytes.size <= UINT32_MAX &&
        intern(ctx, bytes.data, bytes.size, out) &&
        out->length == bytes.size && out->length <= UINT32_MAX - out->offset;
}

static inline bool marvel_attack_first_frame_is_reaction(const MarvelCookedFrameMessage *m)
{
    return m->kind == MARVEL_COOKED_FRAME_CUSTOM && m->custom_type == 1;
}

/* Scratch writes are provisional. On failure discard scratch/text insertions;
 * out is published only after the whole selected physical frame succeeds. */
static inline bool marvel_project_attack_first_frame(
    const MarvelStockAnimCatalog *catalog, MarvelCookedBytes actual_catalog_identity,
    const MarvelAttackFirstFrameProof *proof,
    uint32_t reaction_first, MarvelExtAttackFirstFrameReaction *rows, size_t cap,
    MarvelExtIntern intern, void *ctx, MarvelExtAttackFirstFrame *out)
{
    if (!catalog || !proof || !intern || !out || !catalog->clips || !catalog->frames ||
        !actual_catalog_identity.data || !actual_catalog_identity.size ||
        actual_catalog_identity.size > UINT32_MAX || !proof->packed_source_identity.data ||
        actual_catalog_identity.size != proof->packed_source_identity.size ||
        memcmp(actual_catalog_identity.data, proof->packed_source_identity.data,
               actual_catalog_identity.size) ||
        catalog->meta.clips != catalog->nclips ||
        catalog->nclips > UINT16_MAX || catalog->nclips != proof->packed_clip_count ||
        catalog->nframes != proof->packed_frame_count ||
        proof->authored_clip != proof->native_clip || proof->authored_clip >= catalog->nclips ||
        proof->authored_frame != proof->native_frame)
        return false;

    const MarvelStockAnimClipRecord *clip = &catalog->clips[proof->authored_clip];
    if (clip->first_frame > catalog->nframes || clip->first_frame != proof->authored_frame ||
        !clip->value.frame_count || clip->value.frame_count > UINT16_MAX ||
        clip->value.frame_count != proof->packed_frames_in_clip ||
        clip->value.frame_count > catalog->nframes - clip->first_frame)
        return false;

    const MarvelStockAnimRange source = catalog->frames[clip->first_frame].messages;
    /* Native TanmFrame.msgCount is uint8_t; preserve exact range, no wrap. */
    if (source.offset > catalog->nmessages || source.count > catalog->nmessages - source.offset ||
        source.count > UINT8_MAX || source.count != proof->packed_message_slots ||
        (source.count && !catalog->messages))
        return false;

    size_t n = 0;
    for (size_t i = 0; i < source.count; ++i) {
        const MarvelCookedFrameMessage *m = &catalog->messages[source.offset + i];
        if (!marvel_attack_first_frame_is_reaction(m)) continue;
        if (m->value.size > UINT32_MAX || (m->value.size && !m->value.data)) return false;
        ++n;
    }
    if (n > cap || n > UINT32_MAX - reaction_first || (n && !rows)) return false;

    MarvelExtAttackFirstFrame result = {
        .packed_manifest_key=proof->packed_manifest_key,
        .authored_clip=proof->authored_clip, .native_clip=proof->native_clip,
        .authored_frame=proof->authored_frame, .native_frame=proof->native_frame,
        .source_slot_count=(uint32_t)source.count,
        .reactions={reaction_first,(uint32_t)n}
    };
    if (!marvel_attack_first_frame_text(actual_catalog_identity, intern, ctx, &result.authored_asset))
        return false;
    size_t j = 0;
    for (size_t i = 0; i < source.count; ++i) {
        const MarvelCookedFrameMessage *m = &catalog->messages[source.offset + i];
        if (!marvel_attack_first_frame_is_reaction(m)) continue;
        MarvelExtAttackFirstFrameReaction row = {
            .source_message=(uint32_t)i, .only_trigger_once=m->only_once ? 1u : 0u
        };
        if (!marvel_attack_first_frame_text(m->value, intern, ctx, &row.authored_value))
            return false;
        rows[j++] = row;
    }
    *out = result;
    return true;
}
#endif
