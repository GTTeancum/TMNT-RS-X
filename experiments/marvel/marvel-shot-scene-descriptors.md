# Exact ShotProjectile scene metadata descriptors (unapplied)

Original source patch for typed reader and catalog owners: cooked_stage01_roles.{h,c}, cooked_scene_role_bind.{h,c}, cooked_stage01_catalog.c (flattened names only inside this patch; if materializing, apply to owners accordingly). Setter order/primitive widths traced statically from owned serializer methods, the nested wrapper types reuse the existing verified readers. Fully qualified reader names verified against managed type metadata. Lists contain exactly **88 direct Projectile + 28 direct Shot** fields after existing Actor2d inherited descriptors. I1 means one **signed Int32**, I4 four signed Int32; F2 for inline Single pairs. Only reviewed input scope is **already bounded ordinary cooked Scene2d rows**: existing read rejects inline children and nonempty trailing GameObjectTemplate, catalog checks exact cursor end and stages/discards row on failure. Opaque common InstanceProperties remain unchanged and are not applied or treated as final effective overrides. Existing prep catalog is the sole opt-in for the Shot reader switch; generic/materialization sink stays fail closed. Whole scene EOF must still be accepted before using any prep output.

Only exact ParisSerializer.ShotProjectileReadWriter admitted: not base Projectile, Beam, Throwable or another subclass; Projectile descriptor is inherited within the Shot route. Nothing here decodes or accepts standalone templates, continues pool cloning/effective override handling, establishes native class equivalence, installs a render/position owner or enables gameplay. No assets accessed, no byte dumps included, no export/build/test/probe/emulation, and no applied edits. Draft only.


The [separate standalone-root proof](marvel_shot_standalone_root.h) applies
only to already decompressed exact typed direct ShotProjectile data and
a bounded inclusive object size. It reuses the same verified field
descriptors, demands full EOF and explicitly rejects overrides, children,
scene wrappers and untagged runtime clones. This is metadata admission,
not pool/materialization support.
