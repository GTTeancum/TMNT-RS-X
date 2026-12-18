# Scoped Cosmic Hold wiring: one Setup observation, actual residual type

The existing `marvel_cosmic_hold_policy` already consumes
`damage_can_inflict` and separates it from the AttackStats-resolved FX
type. That policy also already owns the order of actual hit shallow clone,
residual live type clone/install, and type-vs-hit overrides. **None of that
is duplicated or changed.** `marvel_cosmic_hold_setup.h` only fills the
missing typed setup/store and corresponding result-stage read contracts:

- At DamageInfoEx.Setup 0x013b–0x0147, after actual type resolve/install
  0x00f2–0x00fe, copy the currently installed type's CanInflictCosmicHold
  onto the actual hit once at that assignment. Preserve both true and
  false; don't synthesize unavailable data. If no AttackStats is passed
  source returns before reaching this leaf. This helper neither retains a
  second hit nor needs a per-hit marker (the reference Setup call owns
  invocation). It doesn't add a field to TMNT's native hit.
- At typed result admission, read that hit's stored flag after actual
  extended-result, DidDamage, and source-attack/type gates. Place it into
  the pre-existing `MarvelCosmicHoldAdmission` field. Keep using the actual
  source AttackStats type for FX, not the hit's live type. The helper
  does not sample the virtual victim predicate or residual sentinel; the
  existing policy still owns those checks.
- Replacing the live DamageType is just a backing-field setter; it
  neither re-runs Setup nor changes the stored flag. A shallow hit clone
  copies the stored flag. Result admission forbids a residual pulse by
  ID, not by clearing its cloned flag. The existing
  `clone_residual_type_and_install` callback must read the shallow
  residual's **current live type**, preserve its Elemental and other
  untouched authored values on the owned type clone, and never use source
  FX type to reconstruct it or rerun typed Setup. Pulse evaluation reads
  the live type and mutable amount on the actual residual at that instant.

Only existing owners can retain those facts across lifetimes. This
source-only adapter is not mounted: no genuine typed hit flag storage,
residual type lifetime or source-aware native Hurt binding was established.
The old policy's exact residual-route predicate must stay false until
those providers exist. No collision edits, new hit format, parallel
status owner, build, test, or push.
