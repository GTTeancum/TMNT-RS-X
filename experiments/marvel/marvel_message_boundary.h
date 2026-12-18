#ifndef MARVEL_MESSAGE_BOUNDARY_H
#define MARVEL_MESSAGE_BOUNDARY_H
#include <stdbool.h>
#include <stdint.h>

typedef enum MarvelMessageDomain {
    MARVEL_WIRE_ENGINE,MARVEL_WIRE_LOCAL_GAME,MARVEL_WIRE_NETWORK_BASE,MARVEL_WIRE_NETWORK_GAME
} MarvelMessageDomain;
typedef enum MarvelMessageMeaning {
    MARVEL_MESSAGE_TRIGGER,MARVEL_MESSAGE_CUTSCENE_LOCK,MARVEL_MESSAGE_CUTSCENE_UNLOCK,
    MARVEL_MESSAGE_SEAT_SPAWNED,MARVEL_MESSAGE_START_TRIGGERED_FADE,MARVEL_MESSAGE_STOP_TRIGGERED_FADE,
    MARVEL_MESSAGE_WAVE_INIT,MARVEL_MESSAGE_WAVE_START,MARVEL_MESSAGE_WAVE_END,
    MARVEL_MESSAGE_ATTACK_RESULT,MARVEL_MESSAGE_PLAYER_ATTACK_STARTED,
    MARVEL_MESSAGE_CHALLENGE_UPDATE,MARVEL_MESSAGE_BREAKABLE_DEAD,MARVEL_MESSAGE_DRONE_DETECTED,
    MARVEL_MESSAGE_BREAKABLE_RELEASE,MARVEL_MESSAGE_ROOM_EXIT,MARVEL_MESSAGE_NETWORK_DAMAGE,
    MARVEL_MESSAGE_MISSION_RESULT,MARVEL_MESSAGE_PLAYER_END_BOSS,MARVEL_MESSAGE_TEAM_READY,
    MARVEL_MESSAGE_TEAM_ROSTER,MARVEL_MESSAGE_TEAM_CANCEL,MARVEL_MESSAGE_TEAM_EXECUTE_REQUEST,
    MARVEL_MESSAGE_TEAM_EXECUTE,MARVEL_MESSAGE_TOSSED_IN_PIT
} MarvelMessageMeaning;
typedef enum MarvelMessageAdapter {
    MARVEL_MESSAGE_NATIVE_EMPTY, /* existing native message, no unmanaged payload to cast */
    MARVEL_MESSAGE_NATIVE_TYPED, /* native concept, explicit real payload conversion required */
    MARVEL_MESSAGE_PRODUCT_ONLY, /* route to opted-in Marvel typed handler only */
    MARVEL_MESSAGE_REMOTE_UNSUPPORTED
} MarvelMessageAdapter;
typedef struct MarvelMessageRoute {
    MarvelMessageMeaning meaning;
    MarvelMessageAdapter adapter;
    int native_symbol; /* existing MSG_* or -1; never a retail integer forward */
} MarvelMessageRoute;

/* Pure classification only. No handler or packet dispatch. Caller identifies
 * the actual source message family, selection and payload independently. */
bool marvel_message_boundary(MarvelMessageDomain,uint8_t retail_id,MarvelMessageRoute *);
bool marvel_message_damage_result(int32_t retail_result);
#endif
