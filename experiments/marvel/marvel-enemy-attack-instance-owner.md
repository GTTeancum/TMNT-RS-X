# Native storage route for ordered Enemy attack instances

## Exact shared source lifetime

* Enemy.Init +0x004b loads attacks in non-editor after NonPlayerCharacter
  Init and spawn-FSM init. LoadAttacks first sets up grab ability and
  dispatches virtual SetupAttacks outside editor. SetupAttacks
  +0x000d..0x0088 creates each melee/ranged per-entry instance array
  **only when its array is null**. It then visits each authored settings
  in its actual order, melee then ranged, binding actor + InternalIndex
  and concrete family. Repeat Setup reuses the same arrays and rebinds
  setup metadata; no reseed or frame-time allocations. No verified
  authored list cardinality mutation/reload behavior, so a live content
  change must remain unsupported, not resize or guess old settings.
* Enemy.Reset +0x0043 sets actual CurrentAttackStep to zero. +0x0081
  invokes the same SetupAttacks (independent of the Init editor gate)
  before resetting every existing melee entry then every ranged entry.
  EnemyAttackInstance.Reset sets Cooldown and PriorityTimer to 0 separately
  from Enemy's ordinary _attackCooldownTimer reset. This is when the same
  pooled actor gets new values, not when a camera adds it to a list.
  The audited Enemy.Reset contains **no explicit** _selectedNextAttack
  null assignment or _selectNextAttackCheckTimer clear. Do not add one,
  or infer a hard reset of all selector/attack state from the two arrays.
* Enemy.Tick +0x002e..0x0097: decrement ordered positive separate
  _selectNextAttackCheckTimer then tick every melee and every ranged
  entry in list order, before ring deferred release, Character.Tick,
  spawn FSM, and its later authority-gated generic cooldown. Instance
  Tick decrements positive cooldown, even if this crosses zero; only
  on a subsequent entry Tick starting non-positive/unordered does the
  priority timer add delta. No clamping or leftover time transfer.
  StartEnemyAttack uses actual selected settings' InternalIndex/family
  and stores its authored cooldown, resetting priority to zero before
  setting the attack step/state. Selection/reaction counts and random
  streams are not supplied by this entry-clock leaf.
* Three separate live facts: _selectedNextAttack is a reference to a
  real **settings object** from selection, used before attack to derive
  reach, flight and ring decisions, plus its own next-check delay.
  CurrentEnemyAttack is the actually committed settings object (can
  persist across multiple distinct steps); CurrentAttackStep is its byte
  step. Character.CurrentAttack is the actual global MeleeAttackStats
  object for this step. StartEnemyAttack explicitly clears pending choice
  and its delay after storing current; SelectAttackState first clears
  current before choosing. No single “last attack” native slot can cover
  these facts. _previousAttackWasProjectileAttack is other actor-reaction
  history set from player starts, not either pending/committed Enemy record.

## Allocation decision in pinned native TMNT

The actual native owner exists for **allocation/lifetime**, not for these
fields. source/game.c:1218 allocates fixed Level.enemies (aligned
sceneObjectsAlloc or linearCalloc); :1326–1333 attaches concrete level row
to &L->enemies[o->data] via enemyInit. That initializer memset clears the
cardinality-independent actor once before room registration. Ordinary
sceneSpawnPooled rebinds the same backing actor to the room and runs its
existing Reset/PostReset; it does not call enemyInit or replace the native
object. Native growPool at game.c:895 only supports Projectile, FX and
ParticleFX; cannot grow this Enemy bank by assuming a copied native
Enemy layout. LevelFree :812/:831 owns teardown across room transfer
and product unload, not every scene removal.

Thus one opt-in, Level-owned prepared span of mutable clock pairs can be
partitioned into **disjoint** per-live-Enemy slices from authenticated
melee/ranged counts. Check full aggregate size/overflow/membership once,
attach one slice immediately after true typed actor allocation/init
(after its memset, before first Reset/registration), borrow through the
existing actor owner for room and fixed-pool reuse, free exactly once at
Level teardown after logical detach. Need not copy shared AttackStats or
create another actor registry. No current plan to expose unsafe pointer
relocation or growth; fail closed for unsupported cases. Pending and
committed settings identities can then be held by the actual product
Enemy selection owner as immutable handles into these same ordered
settings (not by matching pointer to the current global attack). Existing
native attackCooldownTimer/currentAttackReach/fixed seven attack pointers
can't store either the timer bank or pending choice. Reuse actual
Character.CurrentAttack, common slot, actor Tick and Reset, not a new
Enemy update loop. Existing editor, reload and connected snapshots remain
unverified.

The small optional clock leaf binds one caller-owned slice, resets exactly
the instance fields, ticks the external actual selector timer and slices,
and applies cooldown to the already-selected exact entry. No allocation,
authored metadata codec, selector, RNG, state/FSM, or mounted native
settings field is added. The current native loader still lacks the
verified ordered settings/step materialization and actual typed actor;
the leaf stays disabled. No tests, builds, exports, or pushes.
