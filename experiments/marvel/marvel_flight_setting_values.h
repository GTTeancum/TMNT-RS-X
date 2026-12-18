#ifndef MARVEL_FLIGHT_SETTING_VALUES_H
#define MARVEL_FLIGHT_SETTING_VALUES_H

typedef struct MarvelFlightSettings {
    float flight_floor_offset;
    float fly_drag_accel,fly_drag_decel;
    float fly_z_accel,fly_z_max;
    float jump_impulse;
} MarvelFlightSettings;

#endif
