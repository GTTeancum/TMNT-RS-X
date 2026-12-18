#ifndef MARVEL_ATTACK_FIRST_FRAME_RECORDS_H
#define MARVEL_ATTACK_FIRST_FRAME_RECORDS_H
#include "marvel_extension_records.h"

/* Semantic records only; not a binary/wire ABI. */
typedef struct {
    uint32_t source_message;          /* original ordinal within frame */
    uint32_t only_trigger_once;       /* canonical serialized bool */
    MarvelExtText authored_value;     /* verbatim typed custom Type 1 value, opaque */
} MarvelExtAttackFirstFrameReaction;

typedef struct {
    MarvelExtText authored_asset;
    uint64_t packed_manifest_key;     /* externally authenticated pack identity */
    uint32_t authored_clip, native_clip;
    uint32_t authored_frame, native_frame;  /* absolute first-frame ordinals */
    uint32_t source_slot_count;       /* includes every unprojected message kind */
    MarvelExtRows reactions;           /* input order, subset: typed Type 1 only */
} MarvelExtAttackFirstFrame;

/* Metadata transport can report exact coverage, not runtime admissibility. */
static inline int marvel_ext_attack_first_frame_all_slots(const MarvelExtAttackFirstFrame *f)
{
    return f && f->source_slot_count == f->reactions.count;
}
#endif
