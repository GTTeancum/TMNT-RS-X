# Typed projectile motion prep (unapplied)

This source-only patch uses the existing bounded cooked role reader to inspect three
exact direct-root classes: ShotProjectile, SpinAndShootProjectile and
SentinelHomingProjectile. The previous Shot-only entrypoint remains available.
The patch neither registers these classes with the scene reader nor admits a
native projectile or sets any live movement state.

Apply only to an isolated, flat recovery source copy with the pre-Shot
`cooked_stage01_roles.c/.h` and the existing
`marvel_shot_standalone_root.h`. The patch has both inherited descriptor
tables and must **not** be stacked on the separate Shot scene-role patch. It
still requires the existing bounded cooked scene primitives/types and does not
add or replace the base reader. No active build or game archive is a dependency
for reviewing these files.

The input is an owner-authenticated ordinary direct cooked template. The role
must match the exact type tag; the inclusive object size, complete ordered
member sequence, nested typed ID tags, and exact envelope/payload ends must
agree. Nonempty InstanceProperties, child objects, reserialized clones,
alternate envelopes, and other concrete root roles are deliberately unsupported.
The returned fields borrow both the original authenticated source bytes and
caller scratch. Treat them as source defaults/metadata, never as resolved
instance state. Preserve signed MoveType as authored (including unknown values);
selected prototype and typed same-member generation proof are separate before
anything can be materialized. No stock pack or scene registry changes.

Source inspection only. Not compiled, tested, exercised on assets, or integrated.
