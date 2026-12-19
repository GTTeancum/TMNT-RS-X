/* marvel_stageid_native.c */
#include "marvel_stageid_native.h"

MarvelNativeStageIdResult marvel_native_stage_id_lookup(
    const MarvelNativeStageIdOps *o, uint64_t id, uint64_t *stage)
{
    bool empty;
    int32_t index;
    size_t count;

    if (!o || !id || !stage || !o->id_is_empty ||
        !o->id_is_empty(o->owner, id, &empty))
        return MARVEL_NATIVE_STAGE_ID_UNAVAILABLE;
    if (empty) {
        *stage = 0;
        return MARVEL_NATIVE_STAGE_ID_NULL;
    }
    if (!o->get_id_cache || !o->live_stage_count ||
        !o->get_id_cache(o->owner, id, &index))
        return MARVEL_NATIVE_STAGE_ID_UNAVAILABLE;
    if (index == -1) {
        if (!o->live_stage_count(o->owner, &count))
            return MARVEL_NATIVE_STAGE_ID_UNAVAILABLE;
        for (size_t i = 0; i < count; ++i) {
            bool equal;
            if (!o->name_equals_id || !o->name_equals_id(o->owner, i, id, &equal))
                return MARVEL_NATIVE_STAGE_ID_UNAVAILABLE;
            if (equal) {
                if (!o->authored_stage_index || !o->authored_stage_index(o->owner, i, &index))
                    return MARVEL_NATIVE_STAGE_ID_UNAVAILABLE;
                break;
            }
        }
        if (!o->set_id_cache || !o->set_id_cache(o->owner, id, index))
            return MARVEL_NATIVE_STAGE_ID_UNAVAILABLE;
    }
    if (!o->get_id_cache(o->owner, id, &index) ||
        !o->live_stage_count(o->owner, &count))
        return MARVEL_NATIVE_STAGE_ID_UNAVAILABLE;
    for (size_t i = 0; i < count; ++i) {
        int32_t candidate;
        uint64_t matched;
        if (!o->authored_stage_index || !o->authored_stage_index(o->owner, i, &candidate))
            return MARVEL_NATIVE_STAGE_ID_UNAVAILABLE;
        if (candidate != index)
            continue;
        if (!o->typed_stage_at || !o->typed_stage_at(o->owner, i, &matched) || !matched)
            return MARVEL_NATIVE_STAGE_ID_UNAVAILABLE;
        *stage = matched;
        return MARVEL_NATIVE_STAGE_ID_FOUND;
    }
    *stage = 0;
    return MARVEL_NATIVE_STAGE_ID_NULL;
}
