# Read-only target eligibility and true native getter boundary

The scoped leaf is original C for EnemyAttackSettings.IsGoodForTarget,
after the real chooser's outer cooldown/reaction/modifier filter and
before any actual hit/launch. It does not synthesize target or ring state.
Unavailable callbacks return unavailable, not an authored rejection/ready
decision. The caller supplies initialized settings, live actor, and its
just-read actual target, borrowed only for this synchronous query. Native
mount remains unwired.

## Source conditions with concrete owners

* Read virtual **attacker** Character.HPRatio after actual settings range.
  DamageTaker.HPRatio is zero if MaxHP is zero, else float HP/MaxHP;
  no cap/normalization. Range.Contains uses ordered inclusive endpoints,
  unswapped. No substitute target HP/armor or stale snapshot.
* Counterintuitive: if RequireCombatSlot is false, return success after
  HP check immediately; all following target conditions are skipped.
  If true, require **nonnull target**, not actual slot presence. The
  real Enemy getter is current target backing field. The ordinary
  TryStartAttack wrapper separately reads actual CombatRingSlot type 1
  and may request a token; neither belongs in IsGoodForTarget.
* With depth check, target.Y−attacker.Y in inclusive authored Depth.
  Ranged(4)+HasLimitedReachProjectile excludes only XY distance squared
  below actual setup _minDistSquare; raw world XY, not projected Y−Z or
  a shot test. Source FNA DistanceSquared squares signed coordinate
  deltas and sums. Use stored squared limit from actual settings setup.
* RequireFlight calls live virtual Enemy.IsFlying; RequireGround checks
  actual Actor2d.IsOnGround then a fresh Enemy.IsFlying and rejects if
  still flying. The base Enemy IsFlying checks _isFlying && IsFlyingType,
  not height or type label. Both authored flags remain separate.
* Direction flags aggregate equal to 14 bypasses directional restriction.
  Otherwise compare target.Z−attacker.Z to +/- half of real GameSettings
  FlightFloorOffset. Strict ordered greater/less choose up/down; equal or
  unordered uses straight branch. Respect real authored direction bits
  and separate per-direction properties; no axis guessed from move mode.

Outer IsAttackValid's special grab index 6 checks the live target's
specific Player grab-reaction state and actor IsFullyOnScreen when target
exists. IsFullyOnScreen is live visibility plus **strict** horizontal
body rectangle inside retained Scene camera X/Size.X, not central
position, a pixel/texture query, or camera collision permission.
TrooperShield uses base TryGetAttackChoiceModifiers (zero, accepts);
do not conflate it with the distinct EnemyShieldCharger, whose override
adds 100 using actual block state + settings InternalIndex.
Modok, PossessedSilverSurfer, Sauron, MasterMold and Taskmaster also have
genuine override candidates; no default zero for unsupported types.

## Reuse honestly

* Native Enemy.target / Enemy.slot / SLOT_ATTACK and existing Player ring
  lease can be reused after exact typed target-role ownership proves live
  current hero when applicable; never search nearest actor from the
  eligibility query. PLAYER_STATE_GRAB_REACTION is native's corresponding
  ordinary semantic state, not the original numeric 31 or all native grab
  variants. Native Enemy actor position/body and target c.obj.pos can
  supply world XYZ; actual body and camera owns visibility.
* Native charIsOnGround is **not** exact: Actor2d source ground threshold
  is ordered <=0.03 plus appropriate body motion; empty scene/body or
  disabled displacement makes GoingTowardsTheFloor true, else 3D speed.Z
  or negative 2D speed.Y <=0. Native Character branch tests <=0 and has
  vehicle/subclass extras. The optional pure base ground leaf uses
  existing body facts without changing Character defaults or collision.
  The source ground timer's update in UpdateGroundDetection also checks
  FallThru and valid scene/body; native charTick currently only checks
  3D contact and displacement. Verify matching clock owner/phase on a
  positively admitted source actor before feeding native timer, and use
  true virtual result for subtype overrides. No second floor sampler.
* Native Character HP/max and live body values can be forwarded only from
  actual compatible damage owner; no hurtOwner alias or subtype override
  assumption. Native flight fields and global typed settings must be
  authenticated by their product owners, not reflect stock class labels.

The complete actual per-row consider callback still needs authorized
live ordered settings/clock association, original state ID resolution,
selected subclass modifier context and the owner getters above. No ring
claim, stored chooser state, damage/launch/animation, build, test,
export or push was performed.

[Ground-clock production](marvel-enemy-ground-clock-owner.md) is also
source-specific. Use the same existing Character field at its original
phase, not a second timer or a new collision probe.
