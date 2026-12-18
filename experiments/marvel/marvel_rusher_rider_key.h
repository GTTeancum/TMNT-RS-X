#ifndef MARVEL_RUSHER_RIDER_KEY_H
#define MARVEL_RUSHER_RIDER_KEY_H

#include <stdbool.h>
#include <stdint.h>

/* Compute one exact key from the actual registered EnemyRusher's live
 * source GUID during its typed Reset. Both arrays use GUID textual field
 * order, not .NET's Guid.ToByteArray order. The caller owns actor proof,
 * the real ordered key list/cursor, and actual pool use. No side effects
 * or output change when source Reset would not create this ordinal. */
bool marvel_rusher_rider_key(const uint8_t live_actor_guid[16],
    bool has_nonempty_rider_path,bool drops_while_moving,int32_t max_drops,
    int32_t ordinal,uint8_t rider_guid[16]);

#endif
