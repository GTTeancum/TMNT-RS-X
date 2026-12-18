#ifndef MARVEL_LASERSTRIKE_WARNING_THRESHOLD_H
#define MARVEL_LASERSTRIKE_WARNING_THRESHOLD_H

#include <stdbool.h>

static inline bool marvel_laserstrike_warning_due(float *actor_local_timer, float dt)
{
    *actor_local_timer += dt;
    return *actor_local_timer >= 0.7f;
}

#endif
