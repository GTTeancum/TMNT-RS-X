# Spin-and-shoot projectile release stays on the same instance

The original actual typed Hel Blade stays with the existing projectile
and retains the supplied direction, acceleration, speed and max speed.
When ordered direction X disagrees with requested facing, it negates
only direction X but all components of both retained speed vectors.
Acceleration and direction Y/Z do not change. Source does not derive
facing from velocity or substitute the native deflection rule.

The existing actor enters spin by a real throw on that same instance.
Release invokes an immediate virtual throw, then the projectile's own
later Idle tick first runs its inherited state work and performs a
separate ready-gated throw. Both calls process the actual base launch
effects, not just geometry or animation. Preserve both calls on the
same projectile; neither re-acquires a pool member. The original base
throw does not consult the trailing play-spawn-sound argument on these
ordinary paths, so passing false is not proof of silence.

Native projectileThrow is the potential existing same-instance owner.
Its current direction recomputation, ignore reset and missing exact
orbit/launch behavior cannot stand in for the verified inputs. This
source-only leaf adjusts retained fields but installs no scheduler,
pool, launcher, packet, build or test.
