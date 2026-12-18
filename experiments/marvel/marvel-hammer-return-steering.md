# Hammer return lives on the original projectile

The typed Throw records the final supplied **maxSpeed** parameter before
base launch. That vector is not the launch speed, current velocity, or an
authored default. Return steering uses its magnitude and the live owner
position plus 52 on Z. C leaf preserves the verified operation order;
there is no runtime equivalence claim with unmatched compiler math flags.

The real Tick keeps the native projectile state machine and animator as
the sole candidates to drive this actor. Hammer's source spin state needs
its own registered state identity; native numeric slot 3 already has a
different meaning. Entering spin selects the true Hammer clip and resets
the body vectors and movement factors. Native vector reset alone isn't
proof the remaining factors reset. Catch is at most 30 in ground-plane
XY, distinct from the Shield's 3D catch. Outbound maximum distance is
an ordered 3D comparison against the actual authored value. The
positive spin idle limit is strictly exceeded before its return request.

The real recall sends a direct self notification. Normal recall sets
the return flag and plays sound; a force-end request only goes to death
with authority. Neither relaunches nor creates an object. Actual Dead
entry, after the inherited death work, can tell its typed owner about
recorded positive hits; that signal does not prove a physical catch.
That effect remains in the real owner, not in the steering leaf.

Materialization, actual animation/state registration and live
movement-factor/owner bindings are not installed. No false numeric
mapping, new scheduler, packet, build or test.
