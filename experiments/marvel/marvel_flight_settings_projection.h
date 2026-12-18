#ifndef MARVEL_FLIGHT_SETTINGS_PROJECTION_H
#define MARVEL_FLIGHT_SETTINGS_PROJECTION_H
#include "cooked_game_settings.h"
#include "marvel_flight_setting_values.h"

typedef struct MarvelFlightSourceSettings {
    MarvelFlightSettings values;
    unsigned seen;
} MarvelFlightSourceSettings;

/* Attach to the existing importer field visitor. Stage the exact root
 * settings for the selected product; no native collision/render includes. */
bool marvel_flight_source_field(MarvelFlightSourceSettings *,const MarvelCookedGlobalField *);
bool marvel_flight_source_finish(const MarvelFlightSourceSettings *,MarvelCookedGameSettingsResult,
                                 MarvelFlightSettings *);
#endif
