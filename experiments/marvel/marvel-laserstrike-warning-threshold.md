# LaserStrike warning uses the existing actor state clock

LaserStrike is its own Projectile subclass. After the ordinary reset it
hides the existing warning marker, reads the actual playfield height at
the live position, stores the source vertical offset and enters its
registered Warning state without exiting a prior state. Do not map its
managed numeric state to native Throwable.

Warning stops the real main animation without resetting its frame,
records the marker position, shows the authored marker and clears the
existing actor timer. Its state tick advances that timer by dt once and
requests the real Idle transition at the ordered threshold of 0.7
seconds. The transition hides the marker, resumes the main animation
and does not throw or spawn another actor. The marker animation is
ticked separately after the inherited projectile tick and is skipped
on the transition frame because it is already hidden.

The native state, timer and animator owners are the reuse path after
the actual subtype, projection, marker and inherited projectile
behavior are bound. A paused or hidden main animator does not prove
that the warning has no attack boxes. This leaf changes no damage,
physics, rendering or scheduling and is not enabled. No builds or tests.
