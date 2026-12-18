#ifndef MARVEL_CAMBLOCK_POLICY_H
#define MARVEL_CAMBLOCK_POLICY_H

/* Product-specific policy using existing TMNT engine types. */
#include "camblock.h"

typedef enum MarvelRegisteredWaveAction {
    MARVEL_REGISTERED_RETAIN_ONLY,
    MARVEL_REGISTERED_RESET_AND_ACTIVATE,
    MARVEL_REGISTERED_INVARIANT_FAILED
} MarvelRegisteredWaveAction;

/* Caller first appends an existing registered member. Only RESET_AND_ACTIVATE
 * enters the existing scheduler's post-reset list. Authority is caller-owned. */
MarvelRegisteredWaveAction marvel_registered_wave_policy(const LvlWave *,const SceneObject *);

/* ResetWave skips both entries for a common authored GroupID, independent
 * of Disabled or tier overlap. Data adapter must canonicalize GroupID. */
bool marvel_skip_group_reset(const CamBlock *,int row);

/* Run for a resolved group member after Disabled and duplicate policies.
 * True leaves both flags untouched; false writes Active and StartActive
 * false. Both branches deliver the existing symbolic wave reset event. */
bool marvel_keep_group_reset_flags(const CamBlock *,int row,const SceneObject *);

int marvel_current_wave_threshold(const LvlWave *,bool has_next_eligible);
bool marvel_camera_activation_due(const LvlCamBlock *,bool auto_scroll,
                                  bool center_in_activation_area,float path_ratio,
                                  float midpoint_ratio);
#endif
