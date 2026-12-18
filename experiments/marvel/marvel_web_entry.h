#ifndef MARVEL_WEB_ENTRY_H
#define MARVEL_WEB_ENTRY_H
#include "character.h"

typedef enum MarvelWebRoute {
    MARVEL_WEB_NO_ROUTE, MARVEL_WEB_PREPARE, MARVEL_WEB_SWING, MARVEL_WEB_KICK
} MarvelWebRoute;
typedef struct MarvelWebEntrySettings {
    float swing_start_height;
    int32_t kick_start_height;
    float adjust_time,release_speed_z,deceleration;
} MarvelWebEntrySettings;
typedef struct MarvelWebEntryOwner {
    /* Actual WebSwing owner fields retained across source FSM calls. */
    Vec3 start_position;
    float local_timer;
    MarvelWebRoute next;
} MarvelWebEntryOwner;
typedef struct MarvelWebEntryOps {
    void *ctx;
    bool (*change_existing_route)(void *,Character *,MarvelWebRoute);
    bool (*real_jump_up_clip)(void *,Character *,const char **);
    /* Binds the real collision owner's FallThru flag, not IgnoreWalls. */
    bool (*set_fall_through)(void *,Character *,bool);
} MarvelWebEntryOps;

bool marvel_web_request(Character *,MarvelWebEntryOwner *,const MarvelWebEntrySettings *,
                        const MarvelWebEntryOps *,MarvelWebRoute);
bool marvel_web_prepare_enter(Character *,MarvelWebEntryOwner *,const MarvelWebEntryOps *);
bool marvel_web_prepare_tick(Character *,MarvelWebEntryOwner *,const MarvelWebEntrySettings *,
                             const MarvelWebEntryOps *,float);
bool marvel_web_prepare_exit(Character *,MarvelWebEntryOwner *,const MarvelWebEntrySettings *);
#endif
