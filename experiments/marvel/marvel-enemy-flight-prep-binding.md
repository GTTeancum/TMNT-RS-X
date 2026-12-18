# Enemy flight: actual actor data without player catalog lineage

Prepared a narrow projection from the **same accepted typed Enemy object**
already visited by the cooked role decoder. Unlike Player hero traits, these
flags/ranges and flying AnimationIDs are on the authored physical actor
itself. They do not need CharacterManager, selected seat, a name match, or a
scenario fixture. No data or files were exported.

| Projected source fields | Owned serializer / runtime anchor |
|---|---|
| IsFlyingType, StartFlying | EnemyReadWriter 0x0433 and 0x071d; Enemy.Reset 0x01fe–0x0222 uses type and !EditorMode to set mode and call Setup. |
| CanSwitchFlyingToTarget, FlyLimitedByCamBlockSettings | 0x021a and 0x0375; live Enemy.ShouldBeFlying reads these separate authored controls, uses actual camera-block eligibility and actual target/selected attack. |
| FlyingRecoverDelay, SwitchFlyingToTargetDelay, SwitchFlyingToTargetDelayInitial | 0x0368,0x077e,0x079e; each consists of the two actual Range endpoints in source order and retains their distinction. Source Range constructor does not reorder; sampling policy, not decode, handles ordering. |
| BlockAnimFlying, IdleAnimFlying, RunAnimFlying | 0x0136,0x0426,0x05d2; preserved as borrowed, typed AnimationID payloads from exact visitor. The existing actual animator resolves them only while the source data remains valid; no clip inference or empty-value fallback from this projection. |

The projector only consumes a fully bounded original role row (Enemy,
EnemyRusher, TrooperShield, Beetle currently handled decoder tails), validates
correct owner/type/width, requires each exact source field once and commits
on complete row EOF. This supports extraction of inherited settings; it
does not authorize running subclass behavior. Outer typed scene/template
loader still owns full EOF/provenance and publication. Existing prep decoder
has an older Stage01 name only; the projector reads no stage name, identity
constant, position or instance data.

Important runtime ordering found while mapping the fields:

- Enemy.Reset's **mode/setup and optional position adjustment** are inside
  IsFlyingType && !EditorMode. The real floor lookup uses playfield at
  current Position2D; if active flight and verified tile flags & 0x300,
  raise actual position Z only when below max(Height,0)+authored
  FlightFloorOffset. This is a real reset-only position write, never a
  substitute for future shared physics or a position write in regular Tick.
- Enemy reset **always samples** the initial switch delay at 0x029e after
  its movement component Reset, even for an Enemy that isn't flying.
  Independently StartFlying selects zero recovery or exactly one recovery
  sample. No gating on actor visibility/camera/IsFlyingType here; do not
  prune a draw for degenerate range or move it ahead of other reset work.
  Existing native sceneRandomFloat uses the right float scaling/ordered
  endpoints shape, but actual stream/call site and other reset draws must
  be bound; this projector consumes **no RNG**.
- Enemy FlightFloorOffset getter in the ordinary base returns authored
  GameSettings value, not one of these per-actor ranges. Actual IsFlying
  and ShouldUpdateFlyingMovement are mutable values, not prep flags.
  Current selected EnemyAttackSettings.RequireFlight is a separately
  sourced nested row and not inferred here from the character or clips.
  Camera occupancy identity and live state changes remain the existing
  independent owners. No live flight or timer callbacks are installed.

Source-only; no native runtime edits, builds, tests, binary reads other
than static assembly inspection, or pushes.

The [base Enemy decision](marvel-neutral-enemy-flight-decision.md)
applies the actual order of terrain, camera, attack, target and timers at
the original state-owned callsites. The product Enemy kind and loaded
actor binding still do not exist in native. Do not route it as a stock
FootSoldier or alter the common tick.
