#ifndef MARVEL_TEAM_SPECIAL_PROTOCOL_H
#define MARVEL_TEAM_SPECIAL_PROTOCOL_H

#include "scene.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum {
    MARVEL_TS_READY = 85, MARVEL_TS_SYNC_WAITING = 86, MARVEL_TS_CANCEL = 87,
    MARVEL_TS_REQUEST_EXECUTE = 88, MARVEL_TS_EXECUTE = 89
};
/* Byte PlayerID namespace bounds the admitted locally assembled readiness list. */
enum { MARVEL_TS_IDS_MAX = 256 };

typedef struct {
    uint8_t *bytes;             /* caller-owned capacity; separate waiting and activated storage */
    uint16_t count, capacity;   /* caller-owned state on the actual Player */
} MarvelTeamIDs;
typedef struct {
    SceneObject *object;
    const void *player_info;    /* exact opaque native GamePlayerInfo, valid during message */
    uint8_t player_id;
    bool is_network_player;
    bool is_local_host_info;    /* equality to the real local host GamePlayerInfo */
    bool network_uid_is_host;   /* nullable/unknown must be false, compare actual host UID */
} MarvelTeamIdentity;

typedef struct {
    uint8_t ids[MARVEL_TS_IDS_MAX];
    uint16_t count;
    int32_t random_value;
    const void *player_info;    /* request or successful solo cancellation only */
} MarvelTeamMsg;

typedef struct {
    Scene *scene;
    MarvelTeamIdentity self;
    bool network_connected;
    bool active, ko;            /* current dynamic owner/scene state at receipt */
    bool *held, *released, *ready;
    MarvelTeamIDs *waiting, *activated;
    void *actor;
} MarvelTeamOwner;

typedef struct {
    void *ctx;
    /* Borrow payload for synchronous scene dispatch; preserve send-over-network and reliable flags. */
    void (*send)(void *, Scene *, SceneObject *, int, const MarvelTeamMsg *, bool, bool);
    int32_t (*next_stock_random_int)(void *);
    void (*clear_special_release_buffer)(void *, void *actor);
    bool (*start_special)(void *, void *actor, bool team);
    void (*stop_special_hold_without_cancel)(void *, void *actor);
    /* Source-ordered initiator-only receipt after real StartSpecial succeeds. Optional
     * when audio is outside scope; carries real ordered IDs and shared RNG (no new RNG). */
    void (*accepted_team_activation)(void *, void *actor, const MarvelTeamMsg *);
} MarvelTeamOps;

static inline bool marvel_ts_list_valid(const MarvelTeamIDs *list)
{
    return list && list->bytes && list->capacity <= MARVEL_TS_IDS_MAX &&
           list->count <= list->capacity;
}
static inline bool marvel_ts_owner_valid(const MarvelTeamOwner *o)
{
    return o && o->scene && o->self.object && o->self.player_info && o->actor &&
           o->held && o->released && o->ready &&
           marvel_ts_list_valid(o->waiting) && marvel_ts_list_valid(o->activated) &&
           o->waiting != o->activated && o->waiting->bytes != o->activated->bytes;
}
static inline int marvel_ts_find(const MarvelTeamIDs *list, uint8_t id)
{
    for (uint16_t i = 0; i < list->count; ++i)
        if (list->bytes[i] == id) return (int)i;
    return -1;
}
static inline void marvel_ts_send(const MarvelTeamOwner *o, const MarvelTeamOps *ops,
    int message, const MarvelTeamMsg *data, bool send_over_network, bool reliable)
{
    ops->send(ops->ctx, o->scene, o->self.object, message, data, send_over_network, reliable);
}
static inline bool marvel_ts_announce_after_valid_hold(MarvelTeamOwner *o, const MarvelTeamOps *ops)
{
    if (!marvel_ts_owner_valid(o) || !ops || !ops->send || *o->released) return false;
    if (*o->ready && marvel_ts_find(o->waiting, o->self.player_id) >= 0) return true;
    marvel_ts_send(o, ops, MARVEL_TS_READY, NULL, true, true);
    *o->ready = true;    /* after synchronous 85 fanout, exactly like UpdateSpecialHold */
    return true;
}
static inline bool marvel_ts_dispatch_accepted_release(MarvelTeamOwner *o, const MarvelTeamOps *ops)
{
    if (!marvel_ts_owner_valid(o) || !ops || *o->released) return false;
    if (*o->ready && o->waiting->count > 1) {
        if (!ops->send) return false;
        const MarvelTeamMsg msg = {.player_info = o->self.player_info};
        marvel_ts_send(o, ops, MARVEL_TS_REQUEST_EXECUTE, &msg, true, true);
        return true;     /* request, not confirmed start */
    }
    return ops->start_special && ops->start_special(ops->ctx, o->actor, false);
}
static inline bool marvel_ts_send_cancel(MarvelTeamOwner *o, const MarvelTeamOps *ops, bool solo_start)
{
    if (!marvel_ts_owner_valid(o) || !ops || !ops->send) return false;
    if (solo_start) {
        const MarvelTeamMsg msg = {.player_info = o->self.player_info};
        marvel_ts_send(o, ops, MARVEL_TS_CANCEL, &msg, true, true);
    } else if (*o->ready) {
        marvel_ts_send(o, ops, MARVEL_TS_CANCEL, NULL, false, false);
    }
    return true;
}

static inline bool marvel_ts_handle_player_event(MarvelTeamOwner *o, const MarvelTeamOps *ops,
    int message, const MarvelTeamIdentity *sender, const MarvelTeamMsg *msg)
{
    if (!marvel_ts_owner_valid(o) || !ops) return false;
    /* A non-null sender here means an actual admitted Player in same scene. 86 does
     * not require a Player sender in stock; its typed payload is independently validated. */
    const bool same_object = sender && sender->object == o->self.object;
    switch (message) {
    case MARVEL_TS_READY: {
        if (!sender || !sender->object || !sender->player_info) return false;
        const bool coordinator = !o->network_connected ? o->self.is_local_host_info :
            (o->self.is_network_player && o->self.network_uid_is_host);
        const int found = marvel_ts_find(o->waiting, sender->player_id);
        if ((coordinator && !ops->send) ||
            (found < 0 && o->waiting->count == o->waiting->capacity)) return false;
        if (found < 0) o->waiting->bytes[o->waiting->count++] = sender->player_id;
        if (same_object) *o->held = true;
        if (coordinator) {
            MarvelTeamMsg response = {.count = o->waiting->count};
            memcpy(response.ids, o->waiting->bytes, response.count);
            marvel_ts_send(o, ops, MARVEL_TS_SYNC_WAITING, &response, true, true);
        }
        return true;
    }
    case MARVEL_TS_SYNC_WAITING:
        if (!msg || msg->count > o->waiting->capacity) return false;
        o->waiting->count = 0;                  /* Clear then AddRange, preserve order */
        memcpy(o->waiting->bytes, msg->ids, msg->count);
        o->waiting->count = msg->count;
        return true;
    case MARVEL_TS_CANCEL: {
        if (!sender || !sender->object || !sender->player_info ||
            !ops->clear_special_release_buffer) return false;
        ops->clear_special_release_buffer(ops->ctx, o->actor);
        *o->released = true;
        *o->ready = false;
        const int found = marvel_ts_find(o->waiting, sender->player_id);
        if (found >= 0) {
            const uint16_t idx = (uint16_t)found;
            memmove(o->waiting->bytes + idx, o->waiting->bytes + idx + 1u,
                    (size_t)(o->waiting->count - idx - 1u));
            --o->waiting->count;
        }
        if (same_object) *o->held = false;
        return true;
    }
    case MARVEL_TS_REQUEST_EXECUTE: {
        if (!sender || !sender->object) return false;
        const bool coordinator = o->self.is_local_host_info &&
            (!o->network_connected || !o->self.is_network_player || o->self.network_uid_is_host);
        if (!coordinator || !o->active) return true;
        if (!ops->send || !ops->next_stock_random_int) return false;
        const int32_t rng = ops->next_stock_random_int(ops->ctx);
        MarvelTeamMsg response = {.count = o->waiting->count, .random_value = rng};
        memcpy(response.ids, o->waiting->bytes, response.count);
        marvel_ts_send(o, ops, MARVEL_TS_EXECUTE, &response, true, true);
        return true;
    }
    case MARVEL_TS_EXECUTE: {
        if (!sender || !sender->object || !msg ||
            msg->count > o->activated->capacity) return false;
        const bool sender_ok = !o->network_connected || (sender->is_network_player ?
            sender->network_uid_is_host : sender->is_local_host_info);
        if (sender_ok && !*o->released && (!ops->clear_special_release_buffer ||
            !ops->start_special || !ops->stop_special_hold_without_cancel)) return false;
        /* Retail clears/replaces these BEFORE filtering sender or release latch. */
        o->waiting->count = 0;
        o->activated->count = 0;
        memcpy(o->activated->bytes, msg->ids, msg->count);
        o->activated->count = msg->count;
        if (!sender_ok || *o->released) return true;
        ops->clear_special_release_buffer(ops->ctx, o->actor);
        *o->released = true;
        const bool team = o->activated->count > 1;
        if (!*o->ready || o->ko || marvel_ts_find(o->activated, o->self.player_id) < 0 ||
            !ops->start_special(ops->ctx, o->actor, team)) {
            ops->stop_special_hold_without_cancel(ops->ctx, o->actor);
            return true;
        }
        if (team && same_object && ops->accepted_team_activation)
            ops->accepted_team_activation(ops->ctx, o->actor, msg);
        *o->ready = false;
        return true;
    }
    default:
        return false;           /* keep original native Player event handling */
    }
}
#endif
