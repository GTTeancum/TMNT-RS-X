# Shield bounce decision in the existing projectile owner

Static, unwired source. Shared native pool, projectile ticks, physics,
body and rendering remain unchanged.

- After the actual inherited outcome, the Shield-specific path requires
  live authority, a real result other than Unaffected, and cooldown
  at or below zero. It assigns the actual victim as target before
  DoBounce. The distinct actual target-arrival path uses a strict
  3D distance below 8 after steering and has no additional authority
  or cooldown test at that call.
- The latch starts the original 0.3-second cooldown, decrements the
  count and calls the exact existing selector only when count remains
  positive and the actual throwing owner is present. Otherwise
  clears the target. With no target it sets fly-back without playing
  the explicit return sound. It does not reinitialize count on return
  or clear fields in reset whose source owner did not clear them.
- The existing selector must be an actual provider, not a nearest-enemy
  fallback. It uses live ordered candidates and different comparison
  branches by distance and direction. A real null result is different
  from absent lookup or unsupported subtype.
- Native Boomerang flips X and uses a throw-origin crossing. Shield
  steers toward actual target or moving owner with current speed
  magnitude and catches its owner at strict 3D distance below 18.
  Hammer uses the magnitude of retained launch maxSpeed and a separate spin/return
  phase, and catches at ground-plane XY distance at most 30. Burst adds
  trail lifetime around the existing Shot phases, not another return
  scheduler. No subtype is interchangeable with the plain Shot or
  native Boomerang.

No new target selector, per-hero scheduler, packet or concrete
Shield materialization. Enable only after the verified class,
inherited phases, and actual field/target providers exist. No builds
or tests.

The original Enemy query uses a scene-owned type cache populated at the
first actual query after reset, including queries by other systems. In
ordinary runtime, object addition and removal need not invalidate that
cache. An uncached native object scan at bounce time cannot be assumed
to see the same ordered references, even with correct live filters.
