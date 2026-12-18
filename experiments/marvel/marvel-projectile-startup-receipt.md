# Projectile startup receipt at the real load transaction

Prep-only, unapplied. The original startup installs AttackList before
ordinary ordered Init. Melee projectile-step Setup can resolve and
initialize an attack before it stores the typed backing reference.
The later step Init reads that backing reference. Do not replay Setup,
Init or a lookup to discover the pool.

Observe the same selected and published list, the already-returned
effective typed prototype in the real template setter before clone,
and the actual initialized wrapper/member appended by the existing
pool owner. Bind the exact registered list and the real ordinal under
the append lock; do not allocate, inspect assets or invoke a callback
there. The marked caller supplies source class, generation and actual
lifetime. Retaining the identity objects alone is not lifetime proof.
Joins to the actual bound step must retain responsible row and step
identity. Already-existing members need separate verified reuse
provenance; no synthetic receipt on a no-append path.

The current native exporter does not expose this original callback
sequence. These helpers neither install it nor supply a native pool,
acceptance epoch, format, or file writer. Do not enable materialization
from schema or a receipt alone. No playback, builds, tests or exports.
