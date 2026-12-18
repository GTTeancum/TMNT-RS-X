# Flight: narrowed voluntary exit and airborne entry splice

**No new C or patch:** the existing four-site policy already covers the
branch decisions given exact inputs. The best first installation candidate
is Player.Tick's voluntary **exit**, not generic movement or physics:
it has a reusable native retained Jump buffer. But the existing native
player still lacks the true current hero/capability and live Flight-mode
bindings, plus the internal exit-gravity provider proof and source phase
selection. Do not enable this path by class names, provisional flags, raw
input polling or a test-only flag.

## Voluntary exit is the smallest candidate

- Managed Player.Tick 0x0260–0x0272 is past its crush/room handling and
  resolves actual CurrentHeroInfo and CharacterInfo; if either absent
  the managed tick returns. After the combat-clock decrement the branch
  checks actual hero CharacterInfo.Flying then live IsFlying then
  IsBackBufferActive(3,true), 0x028e–0x02ae, and calls ToggleFlying only
  on success. Toggle clears Jump again, flips live mode, invokes Setup.
  No added HasControl, physical-ground, player-controller poll, or
  per-branch source authority guard. Bound product caller, not a generic
  shared Player early return, owns guard handling.
- TMNT source/player.c:30 assigns BUFFER_JUMP by native symbol, **numeric
  native 2** (native 3 is Backflip; managed 3 is Jump). Native
  isActionBufferActive at 268–275 exactly tests positive time and
  optionally clears; native UpdateActionBackBuffers at 344–345 records
  actual just-pressed Jump. Later native playerTick 9166 updates that
  buffer, 9174 calls shared Character tick. Only a true opt-in Player
  early section after crush handling (9123–9152) and **before** 9166 can
  consume retained BUFFER_JUMP, with matching managed hero/time
  prerequisites named above. Source double-tap tracker ticks *after*
  this decision, and neither its name nor native super-jump timer is
  an exit precondition.
- Native objTick at 9306–9312 can refresh tutorial input before playerTick;
  this isn't buffer publication or authorization to sample current
  pressed input for exit. FreezeFrame has a distinct managed
  UpdateBackBuffers path, not this Tick owner. Don't add the exit to
  Character.Tick, input refresh, native freeze-frame handler or an
  external clock. Do not consume and then discover an unsupported
  authored/body/gravity route. Existing portable policy expects caller
  to pre-establish its real callbacks/readiness.

## Airborne entry is not just held Jump at the apex

- Managed StateJump constructor 0x0144–0x0156 samples effective
  IsTriggered(JumpAction) into _isJumpHeld. Tick 0x01c1–0x01d6 clears
  when no longer triggered, never re-arms until constructor. At negative
  Z speed 0x0386–0x03a5, after earlier swap/movement/state work, it uses
  the **latched not-yet-released** value, current CharacterInfo and authored
  Flying, and !IsFlying. Success toggles and returns; otherwise requests
  Fall and returns. Existing C callback named read_effective_jump_hold
  must provide that actual jump-state latch, not a current button hold.
  In source IsTriggered uses controller + actual IsActivePlayerObject and
  unpaused MainHUD checks; IsJustTriggered has controller/paused gates,
  but not that exact active-player check.
- Native stateJump at 1895+ / 1927+ has a different super-/double-jump and
  mutation/Whirlwind order and combines physical-ground/special handling.
  Native isFullJump only records a raw held-button release and has separate
  other writes/reset (1930,2323,9229); there is no matching constructor
  observation from the active hero and paused-aware input predicate.
  Thus “just use !isFullJump” or put the leaf at the unconditional
  1954 Fall change is not parity for all eligible Player callers.
- Nonnegative Jump's separate quick branch happens after actual
  Actor2d physical-ground/land checks at 0x03e1–0x03f6, then tests
  !IsFlying, ShouldJump (mode/control and room-exit or authority/KO/retained
  Jump), current hero info present, actual virtual CanQuickToggleToFlightHero,
  current hero's authored Flying, then Toggle. Native shouldJump at
  279–284 implements room-exit or nonconsuming buffer but lacks the full
  source logical/authority/KO/mode predicates. That native function is a
  reusable inner read, not equivalent admission. Do not globally change it.
- Base Fall's private UpdateFall is called by actual Player.StateFall,
  **also** Player.StateAttackRising and CosmicGhostRider's rising
  follow-up. It runs its double-jump/sprint work and physical landing
  first, then at 0x0163–0x01a2 the same quick branch toggles and requests
  real Idle. Native stateFall at 2032–2050 uses its own pressed-double-jump,
  Whirlwind and onGround resolver. Treat an ordinary positively selected
  Fall as one actual admitted product path, not a synthetic first jump
  trigger or claim for all those subclasses. RocketRaccoon also calls
  base StateJump from an override. No generic changeState alteration.

**Still needed:** installed typed current-hero Flight/CanDoubleJump and mode
owner, actual pre-base gate placement, effective trigger and Jump-held latch,
trusted virtual jump/recovery and gravity providers, and apply scope that
doesn't change stock TMNT collision/ground. Scope exact loops already
exist in the player/Character tick; no standalone scheduler.

Static review only: no C change, build, tests, export, or push.
