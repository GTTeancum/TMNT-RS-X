# SwordProjectile: local post-outcome hook

Source-derived, explicitly unwired. Existing native Scene, projectile,
combat, and Player owners remain unchanged.

- After the original ordinary collision applies the real hit, it forwards
  the existing result and both actual box indices to the attacker's outcome
  callback. It does this even when that ordinary result did no damage. The
  separate dodge route does not call this outcome.
- The concrete Sword override runs the base projectile outcome exactly
  once, then reads Owner. The base can have already made a distinct inline
  callback. Do not substitute the deflector, hit credit or an earlier
  owner snapshot. Sword's local notification does not add a damage gate.
  In native source the existing candidate site is the projectile branch
  after charApplyAttack in scene.c, where the result and indices are live.
  The existing damage-only owner callback is not this site.
- Use existing sceneSendTo for the ordinary positive local dispatch gate:
  live initialized recipient and installed native callback. No broadcast,
  new bus, new transport, or raw retail numeric message ID. Retain
  the actual stack result only through the synchronous call. Both object
  storages must stay valid through the inline callbacks and re-entry.
- The concrete player's receiver runs its base handling first, checks
  the exact payload type and compares its existing retained sword by
  reference. On match it reads the current position, clears the retained
  reference and assigns the real authored timer. Do not add spawn serial
  equality as a gameplay constraint. A native storage lease exists only
  to prevent using invalid or repurposed pointers.

marvel_sword_local_outcome.h is an opt-in leaf for those proven inputs,
not a native patch. Do not enable it before actual materialization of
the effective Sword class and attested ordinary-outcome and retained
owner providers. No default collision changes, packet support, builds
or tests.
