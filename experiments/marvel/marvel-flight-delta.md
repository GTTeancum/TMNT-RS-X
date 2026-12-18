# Marvel flight adjustment, using native TMNT physics

The stock TMNT native `source/character.c` and `source/physics.c` already
own 3D body integration, camera/terrain collision, gravity and floor-height
tracking. TMNT's vehicle/airborne attacks are not the same as Marvel's
controllable `IFlying` actor policy. This source does not replay an
encounter, implement a second body or classify heroes by name.

Marvel Game.exe `FlyingHelper.SetupFlyingSpeeds` zeros Z acceleration,
speed and max when entering flight. Leaving restores the actor's virtual
gravity and clamps its current speed between gravity max and the authored
jump impulse; ParisMath.Clamp orders reversed bounds. `UpdateFlyingMovementSpeeds`
uses the live floor plus actor-specific flight offset (not sprite Y−Z).
It scales input drag by the correct authored accel/decel parameter,
uses the normalized absolute height error as a signed Z speed cap, limits
a single-step overshoot only when current speed would cross the target,
then writes the existing displacement acceleration. It never writes a
position. ParisEngine `RigidBody.PostTick` computes FloorHeightIgnoringPits
as `max(FloorHeight,0)`. TMNT `physicsBodyFloorHeight` already provides the
retained floor from the same shrunken-body height query; no new collision
pass is performed here.

Use the actual hero or enemy capability, current state and authored
GameSettings/override data. Native `Player.ToggleFlying` first clears the
existing flight buffer, flips its flag, and calls Setup; this module does
not claim to implement the input/activation chooser. No compatibility
fallback for a missing floor/state, unsupported non-3D path or unknown
authored configuration. No build/test/render.

The small player bridge maps the four source moments instead of creating a
new flight FSM: Actor Tick allows an already-flying capable hero to
consume the real flight buffer and switch off; Jump descent can switch on
when the actual effective jump button is held and the hero supports flight;
remaining Jump and Fall quick-enable paths use the native `ShouldJump`
operation before checking the authored capability and virtual quick-toggle
gate. Jump returns on toggle; Fall switches the existing FSM to Idle after
toggle. This must be inserted at the actual already-admitted call sites
after upstream jump/fall/double-jump/ground checks; it is not a new input
poll. Per-hero properties and true native buffer clocks are retained.

`marvel_flight_settings_projection.c` is on the content/import side, not
the runtime actor path. It projects the six actual named GameSettings
floating-point fields into the narrow native settings record only after
the existing typed read completes. It neither synthesizes weapon/level
values nor brings the older Stage01 startup into the runtime dependency
graph. Players use the authored global flight floor offset; actual Enemy
per-class override can still supply its source virtual value at the owner.

The [Player virtual query audit](marvel-flight-owner-edges.md) separates
logical ground and gravity-modifier admission from physical landing. It
also identifies the existing Jump buffer, read at the original pre-refresh
phase for flight exit; there is no new input or demonstrated double-tap
condition. These queries are not mounted on native Player.
