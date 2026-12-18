# TrooperShield charge wall gate and offscreen lifecycle

This is the exact two override leaves for the real managed TrooperShield.
It is not the ordinary per-box shield/parry policy and does not rebuild the
common charge FSM. No concrete native product actor currently owns it.

* TrooperShield.get_HasChargeAttackCollidedWithPlayField returns false when
  its authored StopChargingOnCollideWithPlayfield is false, otherwise calls
  base Enemy. The authored field is already in the actual ordered
  TrooperShieldReadWriter prep tail; constructor default true is not a
  fallback for missing provenance. Enemy's getter short-circuits actual
  RigidBody playfield X, then Y, then CameraCollision.X != zero (unordered
  counts nonzero). Camera Y and Z/floor collision do not enter. Returning
  false suppresses the collision-derived timer update, not the rest of
  shared charge ending, including target-behind and normal recovery.
* Enemy.StateCharge +0x021f invokes this virtual getter only in attack
  delivery after the shared screen-entry latch, camera-collision activation,
  and target-behind delay checks. True sets the existing _localTimer to dt,
  then still runs the common positive-timer decrement and expiration flow.
  Do not set speed or play a stop clip from the derived collision adapter.
* TrooperShield.StateCharge calls Enemy.StateCharge first on all steps.
  Its own Tick tail (dispatch index 1; +0x002f onward) uses live post-base
  authority, _chargeEnteredScreen, !IsVisibleOnScreen, and ordered
  _localTimer <= 0. Zero and negative qualify; NaN does not. It calls
  original virtual Despawn here, not on PostTick. No extra still-in-charge,
  phase, actor motion, IsFullyOnScreen or HP predicate after base returns.
  _chargeEnteredScreen is initialized from fully-on-screen at common
  construction, and only set true in common delivery on fully-on-screen.
  Offscreen warning/deferred time remains in the base owner. Native
  Triceraton stampede uses its own similar latch but is not this owner.
* TrooperShield.get_ShouldFaceSeekMovement separately returns false;
  it is the real class policy at the native shouldFaceSeekMovement reuse
  seam, not an inversion of the attack target or a shield equipment flag.

## Native reuse and stop point

source/character.c:123/:139 already supplies the same playfield contact
predicate as the engine getter: nonzero correction, then sign(correction)
vs approaching MaxSpeed; mismatched sign depends on speed not equalling
current body minus previous position. RigidBody.PreviousDisplacement
indeed means Position−PreviousPosition; existing body collision outputs
and col.camera.x are the intended inputs once same live phase is wired.
Don't approximate with total movement delta, raw correction alone, camera
mask membership, or a new physics query. Phase-specific correctness of the
registered Marvel actor is not proven by the current native helper names.

Despawn is not the current native enemyDespawn shortcut (source/enemy.c:
3359: change main FSM then nested Spawn FSM). The managed default
GameObject2d.Despawn calls virtual Active=false then NotifyDespawn. Enemy
Active=false calls inherited actor/body path, then authority-gated target
token release, SetTarget(null,false), and ReleaseCurrentSlot; base object
setter invalidates active CollisionManager. NotifyDespawn uses connected
role and should-notify gates before self #18; not an unconditional local
message. Reuse native owned collision/ring/list behaviors only after the
actual virtual lifecycle is bound. Neither writing active=false directly
nor calling native stampede despawn proves parity.

Source-only optional leaf and report. No shared changes, tests, builds,
exports, or pushes.
