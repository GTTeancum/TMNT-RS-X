# Projectile template materialization: minimum owned fields and native intersection

Static source only (owned Game.exe, ParisEngine.dll, ParisSerializers.dll; native main f9c48820a0e655d14800647e3165ed97195a81b6). No owned asset sampling, exporter execution, materialization change, compilation, tests or emulator. Original IL addresses below are instructions, **not** byte offsets in ownership assets. A complete authoritative typed reader must accept the whole real selected record (including recursive base/typed child records and any derived body) before giving a projection; don't skip non-selected fields or hunt for marker offsets.

| Needed before a real native projectile can be admitted | Exact source owner and target |
|---|---|
| **Template/class and pool identity** | Effective ProjectileAttackStats.ProjectilePath from existing typed attack row is the pool key, not the source type/name or animation path. Original GameObjectPoolManager.AddPoolInternal @0082–00aa passes a literal SceneInstance: key through as a GameObjectData locator; otherwise PathManager.NormalizePath on Actor2d\\ + exact key. GameObjectData creation resolves actual typed instance/template; retain original pool key separately from normalized locator, asset identity, concrete reader/class, source GUID and actual acquired room/member/growth template. GameObject2dReadWriter.Read @0071–00d4 owns GUID string, name, XYZ, typed RenderPriorityID and StartActive. Cross-check actual native LvlObject/LvlPool and each possible selected member, do not reconstruct identity from a TMNT alias, basename, names/defaults or direct type casts. |
| **Wall handoff shape, depth and basic pose** | Actor2dReadWriter base @0024 then @0033–005a reads four Int32s to CollisionBox; @0062–0074 camera margins. ProjectileReadWriter @05a3–05bc reads VulnerabilityBoxDepth two Single values. Inherited AnimatedGameObjectReadWriter @0062–00cf owns exact AnimationSet string, animator orientation, audibility rectangle, message enable/re-enable and FaceRightOnStart. Native pack maps collisionBox, vulnerabilityBoxDepth, faceRightOnStart and resolved animSet; remaining pose/phase semantics and real current collision shape must be bound, not native-default assumptions. Wall placement uses actual post-spawn body too. |
| **Actual initial arming/damage/target/collider policy** | ProjectileReadWriter @0020–003f writes ActivateDamageOnDeath, ActivateDamageOnPostDeath and ArmingDelay; @0087–00ee typed BounceAttack (AttackID), BounceAnim (AnimationID, @0070), authored BounceCount min/max, rebound scalars; @0115–01cb boundary/camera/tile/projectile interaction/flip/hit and dynamic-animation flags; @0214–0219 CustomAttackTarget source enum, @03fd–0402 NullifyDamageOnDeath. Native LvlProjectile has exact matching storage for simple arming/activation/nullify, bounce range, tile/wall axes, dynamic/flip and target, not a true typed BounceAttack damage slot or force equivalent for all collider/camera/policy flags. In particular CanDieBeforeArmingDelay, separate player-projectile blocking/collision, and signed-ID alternative bounce result must not be dropped if active. No need to port inactive branches or assume they are inactive absent author proof. |
| **Launch presentation and motion ownership** | Base ProjectileReadWriter @0257–0261 DefaultPalette is **AnimationTextureID**, @03db LinkToOwner Bool, @03e8 MatchOwnerPalette Bool, @0433 ProjectileMoveType Int32 (actual metadata Normal=0, Homing=1, SpinAroundTarget=2), @0461 SpawnSound typed SoundID. Those are not equivalent to default native palette/direction. Keep when relevant, as well as active source-derived class branch. Attack row GravityFactor is separate from ThrowableProjectile template GravityFactor; use runtime launch comparison, not relation by spelling. Preserve authored keys/refs even when packed fixed-size strings cannot represent them. |
| **What provides native directional/death clip fields** | Only when actual concrete source includes ShotProjectileReadWriter: base ProjectileReadWriter @0022, then exact typed AnimationID active/pre-active cardinal/diagonal+reverse/flips, deaths and ShadowOverride @0036–0205, and additional RandomActiveFrame/RotateWithThrowDirection/RemoveAttackBoxWhenGrounded/RemoveShadow on actual class. ShotProjectile.ApplyThrowDirection @0011–01a8 chooses those clips, possible shared RNG frame and rotation, then base. Plain Projectile.ApplyThrowDirection @000d–004e only stores direction and updates trail; do not borrow Shot fields for it. BeamProjectileReadWriter :@0022+ instead owns separate segmented beam IDs and geometry; ThrowableProjectileReadWriter calls **Shot** then adds typed TriggeredAttack, AttackTargets, gravity/activation/warning; neither generically aliases a native class by name. Stop on unsupported subtype or active unrepresented branch. |

Pinned native projection tools/pack_level.py:708–722 builds LvlProjectile only for its supported TMNT PROJECTILE_TYPES. Its projClass fallback 0, @isThrowable type-name test and file/attack string resolution are not proof of a Marvel source class. Native tools/level_format.py:925–994 exposes actual named fields and their fixed-width storage; include/level_format.h:2675–2758 is the emitted row. Partial source/native type overlap does not let us construct zero/default rows. Before genuine pool creation: confirm chosen source template and complete selected subtype are representable, prove its actual launcher ordered steps and growth/selector semantics, bind audio/palette/atlas IDs on corresponding real owned asset, and keep separately verified typed pose/owner pipeline. No current admitted materialization.


The [optional scalar checker](marvel_projectile_common_projection_check.h) verifies this intersection on an already genuine native row, not class or materialization.

The [prep pool join](marvel_shot_projectile_pool_prep_join.h) rejects an
unproven typed class, truncated key, overlapping rows or mismatched physical
members. In pinned main, the existing extractor reports each source pool key
and template, but pack_level.py omits ShotProjectile from its projectile
whitelist and loses accepted source GUID/locator provenance in LvlPool and
LvlObject. Neither toggling the whitelist nor using class zero establishes
a real Marvel pool. No native projectile is newly admitted by this checker.

The [unapplied producer tap](marvel-pool-provenance-emitter.md) can observe
the same typed source objects and staged physical output without altering the
default pack. It still rejects ShotProjectile until genuine class mapping and
runtime projectile lifecycle are independently verified.

The [optional pre-adoption lease check](marvel_shot_effective_pool_lease.h)
compares a future real effective source template to the actual selected
native pool member, Level data row and scene/member lifetimes. It does not
assert that comparing pointers proves source identity. Current native
selection and adoption occur in the same call; there is no live pre-adoption
supplier and the checker is not invoked.
