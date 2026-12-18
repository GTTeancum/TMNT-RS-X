# Fixed Normal Shot death timer: tiny unapplied native patch

Pinned native main f9c48820a0e655d14800647e3165ed97195a81b6, `source/projectile.c`. Original ShotProjectile.StateDead observes its old timer before the base tick advances it; native nonblink stateDead currently advances before that decision.

The switch stays in the real native nonblink Dead tick; it neither adds a timer nor installs a scheduler. Do not define TMNX_MARVEL_FIXED_SHOT_DEATH_TIMING. At default preprocessing the affected C tokens and their order remain unchanged. Availability of a verified fixed projectile, true death transition identity and an actual product provider is unresolved; macro without provider fails to link rather than silently enabling. The existing native lookup is not authoritative proof, only an additional check against actual AnimSet clip selected by a future provider; the provider must reject incompatible source identity, row IDs, or callbacks. It need not approve any unsupported death entry/shadow/teleport/bounce/damage/phase behavior. The patch is limited to positive authored duration and the true current death clip only. Once transition completed or the animator changed phase, do not move the timer: no threshold is consumed there. Blink and native TMNT profiles are left alone. The provider's approved post-death callbacks run at the old timer; its single existing advance then occurs before native animator stop and wait/despawn.

Unapplied source draft; no build, test or run.

