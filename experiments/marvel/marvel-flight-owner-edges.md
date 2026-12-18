# Flight: actual input, state owners, and logical-ground queries

The existing delta already implements SetupFlyingSpeeds, vertical tuning and
four voluntary Player decisions. Keep them under the actual player and body
owners. Biggest missing native binding is the real Player-mode/query and
input phase, not another body integration routine. Added only the two
positively decoded Player virtual query terms, unattached.

## Ownership and input

- Player.set_IsFlying only stores a field. ToggleFlying clears the existing
  Jump buffer (slot 3), flips that field, then calls SetupFlyingSpeeds.
  UpdateBackBuffers 0x0208–0x022c records just-triggered controller.JumpAction
  with authored InputBackBufferDuration. Ground rising-attack slot 7 is
  distinct. IsBackBufferActive(3,true) consumes strictly positive time
  (unordered false); ShouldJump checks HasControl, !IsFlying and the source
  room-exit/authority/KO gates and queries (3,false). Do not allocate a
  second flight input or interpret raw held input as the buffer.
- Player.Tick 0x028e–0x02ae can take the existing active buffer and toggle
  OFF only for current authored flying hero already flying. This is earlier
  than UpdateBackBuffers at 0x056c and Character.Tick at 0x0669. Native
  Player tick has a later buffer-input phase before charTick (player.c:9166,
  9174); an exit must read retained input at the earlier matching gate, not
  poll input again in common Character or after updating the buffer. The
  existing state FSM inside Character.Tick owns Jump/Fall activation.
- DoubleTapTrackAction("PlayerJump") is Reset and Tick'd (Player.Tick
  0x02b4–0x02c0, after the exit decision). Examined direct field uses show
  no query/consumer connecting it to ToggleFlying. Do not infer a
  double-tap requirement. Jump descent checks existing _isJumpHeld after
  negative Z speed. Remaining quick Jump/Fall paths use ShouldJump and
  actual virtual quick-toggle (base: !CanDoubleJump when CharacterInfo
  exists), then authored Flying. Ordinary Fall tests physical
  Actor2d.IsOnGround before quick toggle. Jump returns on toggle; Fall
  requests existing Idle. Toggle does not play an animation directly.

## Non-toggle exits and distinct entry

Player.Reset 0x00a8 clears flight, separately resets flying-Z offset and
tracker. Deactivate 0x0067, StateKnockdownFall constructor 0x0029, and
StateThrown constructor 0x0029 are raw false writes, no input consume or
Setup. StateAirAttack constructor 0x0028–0x0031 clears only if flying,
then performs its own attack and vertical setup at 0x0036–0x0093. Do not
insert Toggle into those branches. Player.SelectActivatedState sets
swapSettings.InFlight && current hero Flying at 0x022b–0x0242 before valid
collision-safe placement consumes the flag. This is not Jump and requires
actual swap owner. SilverSurfer.StateAttackRisingCoast constructor 0x001d
actually calls Toggle; separate authored Surf FSM, not a general ability.
ReadPacket is its own unsupported route.

## Queries, movement and animation

- Player.get_IsOnGround is subclass logical ground: Actor2d.IsOnGround
  OR IsFlying. Keep body floor/ground crossing and explicit nonvirtual
  Actor2d checks physical. Player.get_CanApplyGravityModifier is the
  GameObject2d base predicate AND !IsFlying; not “turn off gravity
  globally.” Companion header expresses only those two short-circuit
  terms at positively bound Player dispatch, not charOnGround globally.
- Player.HandleMovement 0x004f–0x0079 passes existing run acceleration
  and nonzero effective direction into flight altitude tuning; StateSprint
  0x04e5–0x0522 instead uses authored JumpMoveAcceleration and actual
  sprint-direction vector. Idle constructor preserves flight Z channels
  and uses standard StartIdle; Walk keeps normal movement/animation.
  No generic Player flight-idle animation override was proven. Enemy's
  distinct StartFlyingAnimation selects typed IdleAnimFlying when actual
  current animation ID differs. Do not graft that onto Player.
- Enemy.Tick 0x00dd–0x0155 runs Character, then actual spawn FSM, then
  checks live IsFlying and virtual ShouldUpdateFlyingMovement, uses live
  Acceleration.X and whether MaxSpeed XY is nonzero. Authority/change
  notification comes later; old flight state is captured before base tick.
  It is not an unconditional ordinary Character update.
- The existing note calls the height clamp “would cross target”; executable
  compares abs(speed.z*dt) > absolute gap regardless of old speed sign,
  then assigns signed distance/dt toward target. The existing C arithmetic
  already does this, so no physics rewrite.

Source-only, no runtime hookup, build, test, export or push.

The [native Jump splice audit](marvel-flight-jump-buffer-splice.md)
maps the source input symbol to native BUFFER_JUMP rather than copying
its numeric index, and separates the effective held latch from raw
controls. This is not an enabled input path.

[Fixed-hero flight facts](marvel-native-hero-flight-catalog-binding.md)
propose capturing the original authored flags from the actual catalog.
The [Jump input audit](marvel-active-hero-jump-input-owner.md) reuses
the existing native input sample, but keeps eligibility and the per-Jump
hold latch with Marvel's actual selected hero and controller.
