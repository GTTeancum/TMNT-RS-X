#ifndef MARVEL_MISSION_RESULT_PUBLISH_H
#define MARVEL_MISSION_RESULT_PUBLISH_H

#include <stdbool.h>

struct Scene;
typedef struct MarvelMissionResultSnapshot MarvelMissionResultSnapshot;

typedef enum MarvelMissionResultRoute {
    MARVEL_MISSION_RESULT_NOT_SELECTED, /* ordinary base product path */
    MARVEL_MISSION_RESULT_LOCAL,        /* verified selected product, disconnected */
    MARVEL_MISSION_RESULT_OTHER         /* do not invent connected result transport */
} MarvelMissionResultRoute;

typedef struct MarvelMissionResultPublishOps {
    void *ctx;
    /* Original ParisEngine base implementation returns immediately. Use
     * NULL only for that known no-op, not to omit a real native base effect. */
    bool (*base_before_result)(void *,struct Scene *,bool mission_clear);
    /* Existing result/roster owner builds and retains the full, actual
     * snapshot before seeing MissionClear. Do not use TMNT HUD counters as
     * ersatz product stats. Consumers may retain the owned snapshot. */
    bool (*create_owned_snapshot)(void *,struct Scene *,MarvelMissionResultSnapshot **);
    bool (*set_mission_clear)(void *,MarvelMissionResultSnapshot *,bool mission_clear);
    /* Single existing synchronous typed publish, null sender. This must
     * retain native linked listeners, current Context and final GameInfo/
     * achievement ordering. No direct duplicate Stage Challenge callback. */
    bool (*publish_level_result)(void *,struct Scene *,MarvelMissionResultSnapshot *);
} MarvelMissionResultPublishOps;

typedef enum MarvelMissionResultPublishStatus {
    MARVEL_MISSION_PUBLISH_OK, MARVEL_MISSION_PUBLISH_NOT_SELECTED,
    MARVEL_MISSION_PUBLISH_UNSUPPORTED_ROUTE, MARVEL_MISSION_PUBLISH_INVALID,
    MARVEL_MISSION_PUBLISH_BASE_ERROR, MARVEL_MISSION_PUBLISH_SNAPSHOT_ERROR,
    MARVEL_MISSION_PUBLISH_WRITE_ERROR, MARVEL_MISSION_PUBLISH_DISPATCH_ERROR
} MarvelMissionResultPublishStatus;

/* Only a genuine issuer calls this with its actual outcome. The Scene is
 * the issuing route's still-current Stage context, not its pending target.
 * Caller owns eligibility, authority and its existing source latch. No
 * outcome defaults, extra flags/latches, save I/O or content operations. */
MarvelMissionResultPublishStatus marvel_publish_confirmed_mission_result(MarvelMissionResultRoute,
    struct Scene *,bool mission_clear,const MarvelMissionResultPublishOps *);

#endif
