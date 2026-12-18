# Projectile ellipse orbit: source-only position sample

The original shared SpinAroundTarget takes the actual target pose and
retained spin fields. Sample computes angular rate first, then rate times
elapsed time plus the entry angle. Radius growth is linear. Keep the
original precision/order and elapsed actual actor time; this is not a
constant-acceleration integral. Target Z receives the stored initial
spin-height value exactly as the original code does.

The real far-target reversal owns changing stored angle, radii, growth
and time. The current sample still uses the entry angle captured before
those writes, not the newly stored angle. The original stop decision
uses the calculated completed turns and the prior XY distance; it can
exit without applying the sampled pose. Neither targeting, reversal nor
stopping is moved into this math leaf.

The existing native actor position setter is a candidate only after its
body and animator phase bindings are equivalent to the actual virtual
source setter. This is not a teleport, linear body step, or extra tick.
No integration, compilation, or tests.
