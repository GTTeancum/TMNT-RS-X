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
