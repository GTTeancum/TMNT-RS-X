# Authored fire-weak Enemy burn and detonation

This is a real global Marvel Enemy lifecycle distinct from stock TMNT
player BurntReaction and from Marvel Cosmic Hold. No per-encounter,
template-name, or generic knockdown substitution is involved.

## Admission and owned status

* Character.ProcessAttackResult requires actual
  AttackResultEx, DamageInfoEx, DidDamage, real AttackStats and original
  authored DamageType resolution. Its fire branch +0x01ff..0x029a tests
  **live effective DamageInfoEx.DamageType.Elemental bit 4** (not merely
  the original attack's damage type), actual virtual IsWeakAgainstFire,
  and absence of Burning status. Base Character weakness is false;
  Enemy implements it as authored DamageElementalWeakness bit 4. This
  is not native DAMAGE_BURN or a raw HP check. Already-burning does
  not restart, replace attribution/path or clone a second hit.
* Authored original DamageType supplies optional BurningFXPath (empty
  doesn't overwrite existing path). Add Burning **without** duration
  (nullable absent) through the real Character.StatusEffectList, then
  store attribution: Projectile owner when hit owner is a Projectile
  object, otherwise hit owner. Clone the **live hit instance** via
  DamageInfo.Clone; retain this residual separately. Call OnBurningStarted
  with whether actual result enum is Knockdown. Enemy seeds auto timer
  from authored BurnDetonationTime only for non-Knockdown; Knockdown
  starts auto timer zero to allow genuine impact path. Source Reset
  clears two timers and detonation flag; no extra status updater.
* Enemy.OnStartedStatusEffect starts its burning tinted flash then
  Character's shared effect handler. The latter replaces retained old
  FX if necessary, uses authored status offset with facing, adds Y=.003,
  spawns typed FX from actual path, sets attachment offset before Link
  to the victim, disables DieOnPlayerNull, plays Active once via existing
  animator, and sets explicit false die-on-animation-finish override.
  Burning base update clears reference to inactive FX. Burning end
  stops still active effect and clears effect, instigator, residual
  references. Status list/actor ownership must be the real live lifecycle;
  Character.CanUpdateStatusEffect rejects KO. Not a second general Tick.

## Two distinct detonation edges

* Enemy.OnUpdateStatusEffect runs base first. Burning only: positive auto
  timer subtracts that actual status update dt, and ordered crossing
  <=0 calls DoBurnDetonation then returns, not also ticking recovery the
  same callback. Otherwise, if recovery timer positive, subtract and
  on ordered crossing <=0 clear detonation flag before removing Burning
  through actual status owner. No positive recovery means no removal
  from this code path; don't invent an expiry.
* Enemy.StateKnockdownFall during its existing landed/nonfrozen branch
  checks current Burning and **not yet detonated** before the usual
  bounce/KO/finish, detonates and skips that normal landing branch in
  that phase. Slotted after existing hit reaction and collision update
  gates; source can also use its explicit authority/zero-Z-max/equal
  floor special grounded observation. No arbitrary Y/Z timing or
  second collision query. DoBurnDetonation sets detonation flag and
  authored recovery timer; it **does not** clear the auto timer.
  Preserve both edge conditions rather than adding an assumed one-shot
  lockout to the automatic branch, which does not test detonation flag.
* Detonation before damage: if retained burning FX exists, play its
  authentic Detonate animation, unlink, then set current victim
  position+UnitY*.003. Stop only the matching current burning flash.
  Do this even when no valid credited damage authority. Only if
  stored burn instigator exists and HasDamageAuthority: refresh
  retained residual with false argument, apply victim's normal virtual
  direct-hit interface at its current world position with vulnerability
  index -1 (not boxed), retaining a nonnull non-Unaffected AttackResultEx
  as its current result. Then use authored resolved BurnDetonationAttack
  and radius with the actual **credited** instigator; target mode
  Enemies (source semantic 1), exclusion contains this burning victim,
  no supplied damage object (normal owner generates per affected target).
  Source checks whether the authored attack ID is empty for
  `Assert.Throw`, but this shipping ParisEngine overload delegates to
  an empty stub. It is **not** an early exit; use the live cached
  resolved attack and never substitute a default.
  Shared Character.ExplodeOnCharacters uses instigator's Scene, live
  BeatEmUpCamera's current block, traverses retained wave backwards,
  checks actual Enemy type and excludes victim. No whole room or
  other-camera fallback.

## Minimal native reuse; no activation yet

Scoped reuse: existing native FX pool and fxSetLink/animator for actual
equivalent linked presentation, TintedFlash only on the matching live
animation identity, DamageInfo refresh and charApplyAttackDirect for
verified direct result semantics, and charExplodeOnCharactersEx for
the real credited scene, current block, typed matching wave members and
exclusion (use symbolic mode, not wire integer). Native direct currently
returns bool, not source nonnull detailed AttackResult; cannot reconstruct
current result from that bool. Native Character's stock elements route
classic burn to eligible Players only and it lacks the mounted shared
Enemy Burning status/nullable ownership, exact live typed element/clone,
authored attack lineage and typed active wave/explosion outcome owners.
Those bounded gaps prevent a drop-in wrapper, not a reason to clone
generic damage/collision or force the native Player reaction on Enemy.
`marvel_enemy_burning.[ch]` now stages the typed entry and detonation
ordering, not the missing providers. Entry is at the Character fire branch
after prior elemental/status work and before processed-attack sounds.
On-start goes through the sole existing owner; the subsequent subtype
hook must receive the actual Knockdown result bit. Detonation is called
only on the actor's actual positive auto-timer crossing or its
existing landed/nonfrozen reaction branch; its timer and eligibility
stay at those callers. This policy must not be called as ordinary
tick/apply or given synthetic statuses or effect data.

The engine rereads its live retained FX after animation and unlink,
residual after refresh, and credited instigator after the synchronous
virtual direct hit. This adapter also treats the potentially null
tinted animation identity as the actual comparison, and never coerces
an absent/different effect. Providers must preserve synchronous ownership
and dispatch, not take a snapshot of the actor before these callbacks.
No extra registry or status list, no fallback result from the native
bool-returning direct hit, and no default explosion. A disappearing FX
receiver during the required source sequence is marked unsupported
rather than dereferenced.

The difference is proven against pinned **TMNT-RS-X native code**:
`character.c:1329–1338` makes native BurntReaction a Player-only
special result; `player.c:7204+` owns its finite player reaction;
`character.c:1442+` returns only bool from its public direct hit;
`character.c:663–686` provides a candidate shared current-wave
explosion traversal, not evidence of compatible typed actor, current
camera, exact reentrant damage semantics, or authored attack binding.
No original TMNT retail binary comparison was performed, so absence in
the native port is not proof that every part is exclusive to Marvel
relative to original TMNT retail. Not linked or activated; no build,
tests or export.
