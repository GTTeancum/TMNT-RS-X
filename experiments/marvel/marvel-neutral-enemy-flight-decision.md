# Neutral Enemy dispatch seam and actual Marvel flight decision

**No native kind hook installed.** For an actual authorized, successfully
materialized product actor, the minimal discriminator would be recognized
at the existing loader's Enemy case (game.c:1329–1335) **before**
enemyInit consumes subtype fields or admits actor. The product-specific
strict encoder must already know the verified outer concrete managed
reader/class, actual emitted object/data-row identities, real attached
configuration, and actual native behavior owner. The ordinary format and
legacy pack default behavior remain untouched. The product path must
fail closed on unsupported or missing kind before invoking that encoder:
do not rely on the stock unknown-to-zero enum fallback.

A second switch at enemy.c:4121 is **not** enough. enemyInit itself uses
kind-specific setup/fixed attack slots, enemyReset has distinct branches,
and enemyVT (4059–4101) already installs kind-aware collision, reaction,
Hurt, on-ground, animation, HP and movement callbacks. Exact base-product
binding must reuse the shared sub-primitives behind real source virtuals;
skipping only isBuzzer/Jetpack/Foot in runState and falling into native
stock state switch would not validate parity. Keep actual OBJ_ENEMY role
and concrete allocation rather than a parallel actor list. No verified
authorized materialized Marvel actor could be found at this boundary, so
no placeholder opt-in flag, invented enum, native edits or state dispatcher.

## A real Marvel-only leaf advanced independently

`marvel_enemy_should_fly.[ch]` ports the **base** Enemy.ShouldBeFlying
decision only. It is not the native kind adapter, lifecycle/scheduler,
camera-gate owner, terrain decoder, or toggle implementation.

| Exact managed order | Semantics |
|---|---|
| 0x000c–0x0037 | Current virtual IsFlying and active Playfield Heightmap flags at actual Position2D contain **0x200** → remain flying regardless of later limit/target. Distinct from reset lift's 0x300. |
| 0x0038–0x005b | Re-read actual IsFlying. While not flying (no physical-ground test), if authored FlyLimitedByCamBlockSettings true, look up the actor's actual associated trigger. A found trigger whose CanEnemySwitchToFlying is false rejects before target/RequireFlight. Absent trigger is allowed, missing provider unknown. |
| 0x005c–0x00c5 | Only CanSwitchFlyingToTarget and a non-null current target enter. Actual selected EnemyAttackSettings.RequireFlight wins before switch delay. Otherwise ordered switch timer <=0 and second target observation non-null evaluates retained **first target's** live Z against this actor's FloorHeightIgnoringPits + **global** authored FlightFloorOffset/2; strictly greater. This result (even false) returns directly, not fallback recover timer. |
| 0x00c6–0x00eb | Otherwise ordered recover timer <=0, authored IsFlyingType and !CanSwitchFlyingToTarget restore flight; otherwise retain fresh virtual IsFlying. |

Do not call this leaf every tick. Actual managed base callers include
StateIdle (0x0031 constructor, 0x0108 after UpdateTarget on admitted Tick),
StateSeeking (0x0039, 0x0107), StateRoaming (0x0031, 0x00b7) and
StateStrafeAttack (0x003c, 0x00ef). They control source authority,
preceding actions, mode writes and any real movement setup. Possessed
SilverSurfer and EnemyEvasive override this helper and sometimes call
base from their own exact branches; don't mark their whole path as base
or flatten derived behavior. Real typed field providers from earlier
Enemy prep, actual terrain/target/virtual dispatch and approved actor
mount are still required. Nothing wired or run; no build, test, export
or push.
