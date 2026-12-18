# Marvel WebSwing entry / shared native Character body

TMNT main `source/player.c` has swinging-charge grab attacks, but no
`WebSwing` owner that requests alternate Swing and SwingingKick states and
raises the actor before swinging. The Marvel-only entry adapter uses the
existing Character body/animation and an actual product-selected state
callback rather than an extra physics integrator, new timer tick, or
character-name/encounter exception.

Retail `Game.exe WebSwing.RequestWebSwing / RequestSwingingKick` selects
PreSwing when the absolute difference between current world Z and the
authored height exceeds 2, **without adding the floor at that stage**.
PreSwing entry plays the real JumpUp clip, masks the top camera boundary,
snapshots native position and zeros its own clock. Frozen Tick is a true
no-op. Normal Tick derives the target Z from current floor ignoring pits
plus authored height, applies a cubic adjustment using ParisMath's double
Lerp, never targets below the start Z, writes native body displacement
parameters using FNA's shared reciprocal, sets actual FallThru, and changes
to the selected existing state only at the source endpoint. End restores
the top camera boundary, virtual gravity/displacement settings, and clears
the nullable successor. The adapter does not substitute IgnoreWalls for
FallThru.

This is the verified entry/adjust portion only. Rooted swing movement,
rope presentation, kick hit handling, and actual player admission remain
separate source cases. Unimplemented action/transport is not silently
treated as an ordinary TMNT jump. No tests/build/render.
