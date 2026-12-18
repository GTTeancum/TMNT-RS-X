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
#endif
