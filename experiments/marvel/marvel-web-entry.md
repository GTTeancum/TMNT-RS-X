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

`marvel_web_arc.c` now adds the distinct swing geometry/parameter phases.
The body-target phase runs after audio/shared attack and freeze gates; it
uses actual anchored position, facing, angle and radius to feed existing
native displacement, not to teleport the actor. The numeric tail is
after the real input / wall / direction-reversal branches: approach the
authored radius speed, approach its target radius, advance/cap angle,
wrap at original float pi bounds, then shorten on a real Z collision. A
source-owned lean flag modifies angular limits; the native geometry,
input and owner decide when to apply it. Startup anchor selection,
reversal/stop branches and rope rendering are not claimed here.

The numeric Swing/Kick entry is now separate from art, sound and attack
entry. It retains prior native speed, applies the original speed ratio and
profile-specific height/end-radii/angle limits, and computes the true
physical anchor and angle from the selected authored record. Both modes
use the mirrored physical X offset; the presentation has a separate
offset. The real Kick owner still starts the authored attack after the
body setup and before the sound; this helper neither selects nor plays an
attack. The separate reset/buffer, actor animation, wall/turn and stop
control edges remain with the true product owner.

The arc's directional wall/stop and reversal/lean predicates are also
isolated. The owner first runs its pending genuine Swing/Kick input
branches and advances its own timer/cooldown, then supplies actual
retained camera/playfield X/Z collision. Only the authority reaches the
collision stop decision; it reports the original hit-wall latch and a
request to the real StopWebSwing. Turn sampling uses the character's
physical X/Y, real collision state and controller X; it caps the existing
timer after a reversal and reports the original lean latch. None of this
creates a second frame clock or folds synthetic input into native code.

Exit uses the original sound before the virtual common attack stop for a
live Kick. It reads the real pending route after that callback; a handoff
directly to Swing or Kick does not restore camera/physical settings.
Leaving the pair restores the top camera boundary and gravity cap, uses
the actual hit-wall latch for authored horizontal speed/auto cooldown,
then applies the selected normal or Kick release speed and cooldown and
sets the native deceleration override. No extra attack or sound bus.

The product visit wrapper orders the existing services exactly around
these calculations: loop sound (and an ongoing Kick's native attack
step) before the freeze gate; native displacement request; subtract the
owner's actual local timer and interrupt cooldown; existing jump/attack
offers; true authority/collision-based stop; then turn/lean and numeric
arc tail. The existing Player FSM must call it at the active Swing/Kick
visit. This is a new Marvel ability policy, not a new actor or scene clock;
it does not assert active product wiring, renderer integration, or runtime
parity.
