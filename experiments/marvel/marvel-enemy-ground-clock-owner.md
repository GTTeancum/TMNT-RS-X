# Product Enemy ground-time owner reuse

Prior Enemy target eligibility needs actual Actor2d.IsOnGround with the
source 30 ms grace; changing only its predicate is not enough if the
input clock was produced differently. This unmounted leaf is the exact
clock branch using the already-owned native Character.timeOffGround
field and actual body observations, no second physics or scheduler.

## Source owner and timing

Game.exe Character.Tick +0x00ec..0x00ee calls Actor2d.UpdateGroundDetection
after the earlier Character visual/reaction timers, *before* Character
components and Actor2d.Tick's FSM. Enemy's early attack-entry timers run
before Character.Tick; their eventual state-based eligibility sees the
ground clock through the usual Character/Actor2d path. The clock is not
updated by the picker, charge, body callback or Actor2d.PostTick. Scene2d.Tick
calls Context.Tick before CollisionManager.Tick; the body observation for
this Character Tick is the existing retained correction, not a new ground
probe after this frame's physics step.

Actor2d.UpdateGroundDetection source exact order:
1. If no BodyComponent, no displacement enabled, or no actor Scene,
   leave the retained clock unchanged. Do not replace 'body present'
   with body simulation Enabled.
2. Select raw RigidBody.PlayfieldCollision.Z in 3D, Y otherwise, in
   both cases the value must be strictly negative to enter ground branch.
   Negative correction only resets clock if live RigidBody.FallThru
   false and actual virtual GoingTowardsTheFloor true. NaN follows
   add path; do not infer solidity from position height.
3. Reset clock to 0, else add actual dt once. No epsilon, floor cap,
   or explicit skip solely because local damage/freeze is active.
   Actual Scene/Character Tick gate still controls whether this method runs.

Actor2d.Reset clears clock and real body FallThru; RigidBody.Reset
also clears FallThru and FellThru independently. CollisionManager
TickFallThru clears both later, **after** its collision passes, so
read the current live bit at Character Tick, not an assumed previous
cache or raw map FALLTHRU tile bit. In the investigated managed
Game.exe direct setter callers are WebSwing methods; engine calls are
body ctor/reset/cleanup. This does not license treating absence of a
native field as false for arbitrary product entities, linked bodies,
pool reuse, or upstream unknown paths. A proven restricted no-writer,
disconnected native actor is a possible deliberate provider if all of
its true class/body lifetimes are verified at materialization.

## Native insertion (not applied)

* source/character.c:3099 owns the current clock write and
  Character.timeOffGround. Its native simulation uses 3D correction,
  displacement and going-toward-floor, but has no direct corresponding
  live body FallThru observation (scene.c tile query ignores a tile tag
  for separate geometry calls). Replace this write only for the real
  opted-in typed owner and actual clock. Never call the leaf in addition
  to legacy update. Inactive, no scene, no body, and missing proof must
  not be blurred: the first cases use real lifecycle/unchanged behavior;
  unavailable disables exact product eligibility, not native fallback.
* source/scene.c:984..1023 already ticks actor objects before collision
  batch, so no scheduling or collision rerun required. Existing
  Character displacement/body and retained col.correction are candidate
  providers once actual room dimensionality, PlayfieldCollision
  correspondence, signed motion and state identity are established. Plain
  ground query can then reuse the prior source 0.03 s helper over this
  same owned clock (real subclass virtual overrides still require their
  own path). Do not modify native Character defaults, share one clock
  across pooled owners, infer body setters from names, or mark field
  parity as proven for unsupported 2D/links/connectivity.

No actor scheduling or registry, no native changes, tests, builds,
exports or pushes.
