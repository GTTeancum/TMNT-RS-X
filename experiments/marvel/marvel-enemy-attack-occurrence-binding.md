# Ordered EnemyAttackSettings step to native AttackList

## Source identity and concrete occurrence

* An Enemy instance's MeleeAttacks / RangedAttacks are **distinct ordered
  lists of EnemyAttackSettings**. SetupAttacks allocates its corresponding
  instance counters and EnemyAttackSettings.Setup sets InternalIndex from
  that exact list ordinal, category melee=2/ranged=4, and state ID source
  to actual actor. Source settings ID is distinct from global AttackStats ID;
  actor-local EnemyAttackID finds settings, not damage or a display name.
* Settings.AttackList is another ordered list of CharacterAttackInfo.
  CharacterAttackInfoReadWriter calls real AttackIDReadWriter and stores
  resulting wrapper. Its **final** second serialized GUID wins over the
  indexed-base setter GUID. State reference on the settings likewise
  retains its final authored string for that actor's state resolver;
  no charge name/enum coercion is done in this prep slice.
* EnemyAttackSettings.Setup resolves step zero and uses successful
  MeleeAttackStats for reach/depth. StartEnemyAttack takes real selected
  settings and at +0x0063..0x008d resolves step zero (empty list yields
  null). FinishAttack +0x012b..0x0164 increments the actual byte step,
  then resolves that entry before installing it at +0x038e..0x0391.
  These two paths both cast global AttackID.GetAttack to MeleeAttackStats.
  Even **ranged settings** may resolve a melee-derived sequence attack
  with its projectile referenced below that row; a raw ProjectileAttackStats
  is not a replacement. Original source hierarchy permits MeleeAttackStats,
  EnemyAttackStats and PlayerAttackStats via that base cast; positive
  native semantic class/field congruence is a separate proof. Do not
  search global AttackList for first *matching class* when the first GUID
  match does not cast. Zero/missing GUID cannot supply this concrete edge.
* The actual bounded role visitor knows outer actor reader, cooked scene
  row ordinal/GUID and typed nested family, settings ordinal, AttackList
  ordinal. The small prep-only projector reads one supplied occurrence
  from that real owner with exact row consumption; checks observed list
  counts, both wrapper types, field once, and a nonempty final ID. It
  intentionally neither proves runtime admission nor supplies actual
  attack choices. Caller uses the normal typed Scene2d visitor and
  stages until cooking/whole scene checks pass. Read-side accepts only
  supported Enemy-family roles whose existing reader consumes the whole
  tail, and only plain CharacterAttackInfo items in that reader; no
  guessed BossAttackInfo tail or EnemyRusher direct typed specials.
  Better at actual emission to accumulate each row's occurrences once
  during the same visitor, not repeatedly call this reference decoder.

## Exact emission and current missing load link

The reusable producer seam is **the occurrence while the original bounded
cooked Enemy row and ordered catalogs are owned together**. Resolve the
final GUID through the complete original AttackList (first exact GUID
match irrespective of class) and then check true assignability. Use the
existing unbound attack lineage verifier's witnessed source catalog row
to actual emitted row relation. Project destination refs only when the
same emission transaction also has actual object append and LvlEnemy
append ordinals from the existing enemy provenance seam. Keep separate
outer actor identity, settings family/index/ID and ordered byte step,
actual emitted attack ordinal, and authenticated mounted level + AttackList.
Repeated references are legal: different settings/steps may reach the same
global attack object; don't dedup step occurrences or copy the attack.

Native current content does not preserve this relation: tools/pack_level.py
at 673–683 takes ENEMY_ATTACKS[type] name table, hardcoded overrides,
and seven named/default combat references. Native source/game.c:1327
selects LvlEnemy + live backing slot from retained LvlObject.data, and
source/enemy.c:5149 attaches seven fixed references through attackAt.
None denotes the ordered settings/step list, per-actor settings counters
or source-derived state key. Existing TATK load at source/game.c:4318 is a
flat AttackStats catalog; separate witness can validate/mount those rows,
but there is no ordinary native EnemyAttackSettings list attachment to
consume this step. Do not claim a runtime producer, use fixed attack slots
as an alias, key by JSON/display name, or introduce another registry just
to mount these notes. A future product consumer must use the already-owned
typed Enemy selector and actual selected step in the same actor instance.
No new pack/ABI or native default changes were added.

The [optional emitted-reference join](marvel-enemy-attack-emit-ref.md)
requires the genuine owner to establish the first source match and
one unambiguous forward/reverse emission relation. If it cannot attest
that relation, the row is unsupported, not a replacement attack.

The [retained instance clocks](marvel-enemy-attack-instance-owner.md)
belong to the real actor's ordered settings entries, not the global
AttackList row or native fixed slots. This source does not instantiate
the actor or change its scheduler.
