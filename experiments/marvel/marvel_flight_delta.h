#ifndef MARVEL_FLIGHT_DELTA_H
#define MARVEL_FLIGHT_DELTA_H
#include "character.h" /* Existing native body position and displacement. */

typedef struct MarvelFlightSettings {
    float flight_floor_offset;
    float fly_drag_accel,fly_drag_decel;
    float fly_z_accel,fly_z_max;
    float jump_impulse;
} MarvelFlightSettings;

/* Call at the existing owner's source-equivalent flight entry/exit point.
 * Flight capability and IsFlying belong to the real actor. */
bool marvel_flight_setup_speeds(Character *,bool supports_flight,bool is_flying,
                                const MarvelFlightSettings *);
/* Writes only speed/acceleration/max-speed parameters. Shared physics is
 * still the sole position integrator. Pass the source owner's actual dt,
 * drag input, and capability-specific offset. */
bool marvel_flight_update_speeds(Character *,bool supports_flight,bool is_flying,
                                 const MarvelFlightSettings *,float live_floor_offset,
                                 float authored_drag,bool accelerating,float dt);
typedef enum MarvelPlayerFlightSite {
    MARVEL_FLIGHT_OWNER_TICK_EXIT,MARVEL_FLIGHT_JUMP_APEX_OR_FALL,
    MARVEL_FLIGHT_JUMP_QUICK,MARVEL_FLIGHT_FALL_QUICK
} MarvelPlayerFlightSite;
typedef struct MarvelPlayerFlightOps {
    void *player;
    bool (*read_flight)(void *,bool *);
    bool (*read_character_flying)(void *,bool *character_exists,bool *authored_flying);
    bool (*read_effective_jump_hold)(void *,bool *);
    bool (*consume_flight_buffer_if_active)(void *,bool *);
    bool (*should_jump)(void *,bool *);
    bool (*can_quick_toggle)(void *,bool *);
    bool (*clear_flight_buffer)(void *);
    bool (*write_flight)(void *,bool);
    bool (*enter_idle)(void *);
} MarvelPlayerFlightOps;
typedef enum MarvelPlayerFlightResult {
    MARVEL_FLIGHT_UNSUPPORTED,MARVEL_FLIGHT_CONTINUE,
    MARVEL_FLIGHT_TOGGLED,MARVEL_FLIGHT_DESCENT_CONTINUES
} MarvelPlayerFlightResult;

/* Caller reaches one actual Player branch after executing existing controls,
 * movement, state and grounded guards before that site. For the descent site,
 * DESCENT_CONTINUES lets the existing owner perform its normal fall change. */
MarvelPlayerFlightResult marvel_flight_player_policy(Character *,const MarvelFlightSettings *,
                                                      const MarvelPlayerFlightOps *,MarvelPlayerFlightSite);
#endif
