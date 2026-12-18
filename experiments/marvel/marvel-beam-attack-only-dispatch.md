# Unapplied attack-only Beam dispatch

This original hook belongs only to existing count, sweep and later
result-overlap box reads. It does not change general Character geometry
queries or Projectile vulnerability/parry, which use authored animation
boxes. The normal disabled path is unchanged. The second box read is live
and not a reused sweep rectangle. No new collision pass.

Leave disabled unless the true Beam actor is materialized in an admitted
3D scene, its selected projected inputs stay valid throughout the
existing synchronous attack, and its inherited damage, type, arming and
depth path is equivalent. A separate actual visibility query can mutate
Beam inflation; resolve that owner too. An empty second box cannot undo
a hit already admitted by the original collision path. Geometry alone
is not an activation permit.

Copy the experimental header to the source project only when explicitly
authorized to integrate this patch. No tests or builds.
