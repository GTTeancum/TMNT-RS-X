# ShotProjectile class binding: nearest native owner, no exact existing class

Static only. Owned Game.exe/ParisEngine.dll compared with native TMNT-RS-X main f9c48820a0e655d14800647e3165ed97195a81b6. No current source row admitted, code changes, tests, builds or emulation. Scope is **genuine concrete ShotProjectile**, not plain Projectile, ThrowableProjectile (derived), BeamProjectile, any hero shot or an invented fallback.

**Decision:** PROJ_CLASS_BASE + native non-Throwable lifecycle, Projectile allocation, source-compatible geometry, authored active/pre-active/death fields and existing Animator are the right reuse target. **No existing class code proves exact Marvel ShotProjectile**. Base is a broad TMNT bucket; class table 1–7 adds actual Splinter/Karai/Boomerang/Rahzar/missile behavior, not standing substitutes. Unchanged native pack does not emit ShotProjectile (previous proof). A later explicitly opted-in product binding may reuse existing slots/runtime after proving the deltas; do not turn an unknown class into class0, copy a TMNT actor, or admit as fixed based on missing fields.

| Real source phase | What current native BASE already provides | Minimum additional exact typed ownership |
|---|---|---|
| **Asset and reset** | Real native Level LvlProjectile/Projectile plus active/preactive/death data, shared body/Animator/pool and bounce counter/total. | Actual ShotProjectile reader and template identity, retained typed AnimationIDs and actual packed instance/ordinals, not names looked up in wrong set. Source Init calls Projectile then binds typed IDs to its Animator; Reset calls Projectile then shadow owner (only if HasShadow). Base Projectile.Reset takes shared Range.GetRandomInt for BounceCount even when no bounce branch later executes, resets preactive and sets Idle. Do not elide the draw in a fixed candidate. Outside editor with BounceCount.Min>0, Reset builds actual selected bounce damage; empty BounceAttack explicitly creates DamageInfoEx with signed AttackID=INT32_MIN, **valid**, not fabricated/no-damage. Native has only ordinary damage slot and counters. Exclude live bounce branch until genuinely represented, not merely if BounceAttack ref empty. |
| **Actual ApplyThrowDirection** | Shape is close: preactive-first/then-active fields, default animation0, same basic directional thresholds, reverse, actual flips/trail; shares native animatorSetAnim (not replay-on-same-ID API). | Shot.SelectDirectionalAnimation uses *passed live direction* in every axis test (strict2D abs(Z)>.55, otherwise abs(X)>.3 diagonal and else abs(Y)>.7 vertical); native projectile.c:97–141 uses stored throwDirection X/Y even when passed normalized current speed changes. For true fixed path arguments happen to coincide, but direction/ID/material/phase must be proved rather than assumed. Resolve typed source IDs to actual native ordinal via existing proof, preserve inherited timer/flags. Source first checks direction/clip, optionally RNG frame in active branch (inclusive [0,frameCount−1]) via shared stream, then X flip, scene-selected vertical rule, optional rotation and actual flip setters, **then** base Projectile.ApplyThrowDirection commits raw direction and updates trail. Native stores before selection and has 3D vertical rule only; add narrowly gated exact class branch or prove these observations inert for selected actual template. |
| **Normal Idle / pre-active expiry** | Native stateIdle projectile.c:515+ has shared pre-active timer and active reselect. | Shot.StateIdle derived Tick performs dynamic selection/bounce clip recovery **before** base Projectile.StateIdle. Base Normal branch @00b0–00ea subtracts this same pre-active counter and calls virtual ApplyThrowDirection when it crosses <=0; Homing/SpinAroundTarget are distinct source branches, not defaults. Native does trail/pre-active/time-limit before dynamic source-equivalent work. A fixed authored template can avoid this particular dynamic-before-base mismatch only when actual ChangeAnimDynamically=false and no live bounce animation branch; do not duplicate timer or move source order for every class. Other source flags (especially arming-aware tripping and offscene/activation) still need exact base ownership admission. |
| **Attack box access** | Native Character has existing box/frame/collision channels plus projectile canCurrentlyDoDamage gate for arming. | Source ShotProjectile.GetAttackBox(1-arg/2-arg) and GetAttackBoxCount suppress geometry itself when RemoveAttackBoxWhenGrounded is true and actual **Speed.Z==0**, except when actual current resolved clip is non-empty PostDeathAnimation; no IsOnGround test. Arming/damage gate and movement contact don't substitute. Optional exact class-specific geometry admission at existing shared box entry only; keep unsupported if real typed clip owner absent. |
| **Death** | Native shared stateDead supports clip variants/timers, blink, sound/FX, damage activation and disposal. | Source Shot.StateDead derived chooses death vs grounded death and assigns actual ID/visibility first, optionally removes shadow, **then** Projectile.StateDead base does trail stop/damage/nullify→speed/FX/sound/etc. Native constructor :640–668 does shared damage/FX first, then clip. On nonblink tick Shot checks previous deathTimer to drive transition/post FX and death animation before the base increments timer; native :669+ increments before checking. This can differ for an otherwise fixed Normal shot or frame-zero event. Typed start/death/post-death phases must preserve ordering around existing shared leaf actions; don't create another clock or generalized second FSM. Base teleport-on-death/collision mask/authority requirements still need actual source owner if enabled. |
| **Shadow/ordinary presentation** | Existing object palette, actual projectile stage actor, flipY and optional native same-frame shadow rules (game.c:4028–4053). | Shot has real ShadowRenderer.Init/reset+Tick/PostTick and typed ShadowOverride (correct same owner animation), scoped additional removal and silhouette state. Native snapshot suppresses when scene AllowsSpawningOverPits and does not by itself represent all template shadow types/custom scale/owner palette or death behavior. Reuse renderer with vetted real state, not new renderer or extra texture. |

## A genuine fixed-motion candidate is a proof to find, not a preset

If an actually authored Shot template has MoveType.Normal, fixed direction, no dynamic, random-frame, rotation, bounce attack, speed-Z box override, or custom shadow phase *by verified source fields/actor semantics*, most normal movement and sprite phase scheduling can stay with existing native Base owners. Those are **admission constraints**, not values to write into source or default because a field was unavailable. Direction re-invocation on true deflection/other source paths, preactive marker order, typed ordinals, entire spawn owner differences (zero-vector/GravityFactor/LinkToOwner/MatchOwnerPalette/typed sound), actual wall result and death ordering are independent. That means no current project proof that even such a candidate can be enabled unchanged.

Smallest honest next policy is an opt-in, typed Shot identity and explicit admission under existing Projectile/Artist owners, plus direction/clip selection binding and separate phase-order callouts. Add optional active RNG/frame, scene-specific flips, rotation/box/shadow and bounce only where actual authored class uses them; unsupported classes remain unbound. Shared allocator, Character/pool, Animator, RNG, projectile Tick/clock, physics, audio/FX and renderer stay native. No generic class-table patch, fake placeholder, reintroduced scene work, compile or test here.

The [optional directional selector](marvel_shot_projectile_direction.h)
reuses the verified live AnimSet and native setter for the proven fixed
Normal subset. A changed clip is admitted only if actual source and packed
frame-zero messages are both absent and timing/metadata are verified. A
native setter's inline frame events are not equivalent to the original
Shot setter. Reverse, pre-active and dynamic/lifecycle differences remain
unsupported; no class can be materialized from this source alone.

An [unapplied timing patch](marvel-shot-death-timing.md) isolates a
candidate correction at the already existing native Dead tick's one timer
advance. It does not implement a provider, death-entry effects, or
projectile materialization. Leave disabled until the true class and native
callback equivalence are established.

The [no-bounce wall response](marvel_shot_projectile_wall_response.h) is
only the verified post-contact policy. It preserves true authority/arming
gates and source ground-stop/typed animation behavior. It does not provide
native collision-prefix parity or select an unverified projectile.

The [optional contact snapshot](marvel_shot_contact_capture.h) is scoped to
actual, independently equivalent channels after a completed native body step.
Playfield aggregate includes body response; it is not a tile-only snapshot.
Camera equivalence is independent. Unobserved or unsupported does not mean
zero. No capture is installed and no collision solver changed.

[Projectile reset bounds](marvel_shot_projectile_reset_bounds.h) maps only
verified authored camera and world-boundary flags onto the real native
body. With camera collision disabled it clears the semantic mask bit while
preserving existing top and bottom fields. It is not a camera geometry
equivalence claim and is not installed.

The [authored camera prep projection](marvel_camera_authored_prep.h)
exposes the accepted camera permit/inset and supported actor rows' signed
hull margins. The current complete typed role reader does not admit actual
ShotProjectile; don't borrow another actor's hull or treat authored data as
its live camera anchor or floor value.

An [unapplied scene metadata reader extension](marvel-shot-scene-descriptors.md)
adds the exact inherited Projectile and concrete Shot field descriptors to
the existing typed prep catalog. The standalone pool template, effective
instance overrides and actual native actor materialization remain unbound.

## Keep ordinary Shot on the existing projectile scheduler

The first missing connection is between the effective typed Shot template
and a specific native pool member with proven template and pack ownership.
The native projectile constructor, animator, pool, physics and tick already
own the equivalent shared work. Adding Shot to a name filter or casting it
to the generic base class does not prove that connection. Ordinary wall
contact consumes the actual live body reference; it does not need a live
GUID registry. Do not add one for this path. Authored SceneInstance and
forced-GUID routes are separate and remain unsupported.

After real member acquisition is established, compare the shared throw
entry against the source inputs. Existing native extended spawn takes
acceleration, speed and max-speed vectors, but recalculates direction
from them. Marvel keeps supplied direction (or facing when absent) when
the authored speed-selection branch gives a zero vector. On the real
game-gravity path it also scales both gravity terms by the typed attack
factor. Feed the verified final vectors and decision at the one existing
throw owner only after materialization is proven. No repeat spawn or
separate projectile tick, no native mask cast from managed collision
flags, and no fire-counter/shot callback until a real throw.
