# Mutable effective-type provenance on the local native cap copy

The real shared native `DamageInfo` carries a borrowed `attack` row and
`owner` plus a mutable projected `uint8_t damageType` (combat.h:65–90).
`damageInfoGenerate` copies the row enum at combat.c:66; they are not the
same field. Existing April code directly changes a live hit's projected
type to DAMAGE_NORMAL without replacing its attack row (player.c:4731–35).
Thus recovering an authored AttackStats GUID from the row would not recover
the current effective type, even in the native port. Managed type rewrites
and Hold residuals have the same distinction (or a new genuine type object).

## Existing owners are not suitable scratch context

- Attacker `Character.currentAttackDamage/currentBodyAttackDamage` and
  projectile/generated damage already own producer values. `dIn` need not
  refer to a Character current slot; direct and synchronized callers supply
  other genuine damage instances. Never retrofit these values as ambient
  storage for the cap's type or copied scalars.
- Victim `pendingHit/currentHit/instantaneousHit` are result snapshots
  (character.h:329–352, character.c:1278–86, 1546–1550, 1604).
  `reactionDamage` is a synchronized grab/throw input, not current incoming
  cap storage (1985, 2007, 2087). Overwriting one with scoped provenance
  would violate ownership and can confuse nested synchronous calls.
- Native `CharacterVTable.hurt(c,s,const DamageInfo*)` (character.h:110)
  has no immutable context argument. It cannot presently hand the separate
  provenance to the existing evaluator by virtue of calling convention.
  The current named vtable implementers are Player, Enemy and Breakable,
  with product-specific counters and wrapper paths. Don't pretend all are
  bound, bypass virtual dispatch, or use global/per-character scoped scratch.

## Small fail-closed seam, not mounted

At the verified raw-only cap path, retail shallow-clones the incoming hit,
keeps its current effective type reference, and edits only the scalar
damage/optional Player override. Once a true provider proves the **actual
original live hit** type, the caller can pass that borrowed already-resolved
type explicitly alongside the one synchronous local clone across the
eventual product-specific Hurt binding. Preserve shared type/attack refs,
but evaluate the clone's current scalar fields. Plain synchronous explicit
parameters nest naturally and require no stack-address registry. The
companion adapter projects only that local view, does not allocate identities
or cache mutable values. Equality of native row/owner/hit-id/enum is only a
consistency guard after real proof; it can never authenticate lineage.

Do not retain proof past the synchronous call, into AttackResult, actor
scratch, a delayed status list, or a new type-changing hit. A type-changing
virtual path needs an actual update from its owner, not the stale cap proof.
An owned runtime typed field on DamageInfo could carry provenance without
extra callback parameters, but only if all true source initializers and
type-mutating hook paths bind it; that is not established and no struct or
wire change is proposed here. Fail-closed means the Marvel route stays
disabled until its admission/evaluator/virtual Hurt and lifetime are bound
upstream, not that a detached late check returns “unaffected.”

No compile, test, push or native code wiring.
