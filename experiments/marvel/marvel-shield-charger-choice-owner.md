# True EnemyShieldCharger weight override, not a guard state alias

EnemyShieldCharger and TrooperShield separately derive Enemy; neither is
the other. Actual EnemyShieldChargerReadWriter constructs that concrete
object before invoking inherited Enemy reader. The held concrete
implementation and actual typed runtime actor/settings registration, not
a class string or matching native shield, must authorize this modifier.

EnemyShieldCharger.TryGetAttackChoiceModifiers:

* Initialize extra=0 and read current FSM state 22, which inherited
  Enemy.AddStates registered as virtual StateBlock. FSM.IsInState is
  exactly current state number, not next/previous/transition FSM state
  or render/guard flags.
* If not in 22 and actual EnemyAttackSettings.InternalIndex==0,
  extra=100, admit modifier stage. Otherwise re-read the live state. If
  in 22 and signed InternalIndex>0, extra=100, admit stage.
* Otherwise call inherited Enemy modifier, which returns true with
  extra=0. Index is **category-local** from same actor SetupAttacks
  (actual melee or ranged array ordinal), not global attack ordinal or
  step. There is no family-specific special case. Neither branch reads
  camera, recursions, local/entry clocks, HP, reaction result, or RNG.

The shared Enemy.IsAttackValid calls the override only **after** base
chance/cooldown/grab-screen/reaction gates. The result adds to the real
effective chance, then priority modifier and shared target compatibility
still apply. It cannot revive a rejected or zero base chance row; no
preset choice or extra draw. Nor does it force reweighing: SelectAttackState
can reuse its actual existing pending settings, revalidate the target,
and invoke its existing fallback without a fresh candidate weight call.
The bonus directly serves the existing fresh consider callback only.

## Source providers and scheduler boundary

* The actual EnemyShieldCharger StateBlock constructor plays authored
  BlockAnim, zeros body speed, sets virtual gravity accel/max and assigns
  Actor2d._localTimer from inherited BlockDuration. Its Tick subtracts
  dt, invokes shared virtual SelectAttackState only when updated timer
  is ordered <=0, with no return-value fallback or local reset. While
  waiting or retrying unsuccessfully, retain the same real state/timer;
  the modifier cannot call this edge itself. Native Character.localTimer
  is appropriate existing storage only under correctly registered product
  Block state's tick. Current native enemy.c:2910 block driver sets timer
  zero for turn delay, calls ApplyNormalAttackCooldown and follows
  separate animation/visibility/transition rules: do not alias its state
  or use block animation completion to make the typed modifier eligible.
* The actual incoming ProcessAttackResult checks symbolic **Blocked**
  (managed AttackResultTypeEx=4, not native enum 4) and calls shared
  SelectAttackState *before* base Enemy.ProcessAttackResult regardless
  of current block state. This doesn't by itself produce the +100 result;
  it still depends on fresh enumeration if actually reached and real
  current state. It is not a new delivered-hit or launch callback.
* Existing native per-entry clock storage plan remains usable for shared
  choice admission if typed actor/ordinal association exists. Real
  native camera size/body/screen observations are needed at upstream
  shared readiness for specific grab and range branches, not here.
  Charge's live warning/visibility/collision and recurrence are separate
  EnemyShieldCharger overrides, not TrooperShield's shared charge wrapper;
  must not derive Block from camera or emulate repeat attempts by calling
  this leaf again. No clock, camera, RNG, chooser, timer or effect owner
  was added, only the unmounted typed bonus adapter.

Source-only; no builds, tests, exports or pushes.
