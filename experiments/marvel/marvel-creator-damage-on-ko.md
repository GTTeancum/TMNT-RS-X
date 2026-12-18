# Creator feedback damage: shared exact subtype leaf

Game.exe **TrooperShield.ProcessAttackResult** and
**EnemyRusher.ProcessAttackResult** have identical method bodies except for
declaring type of getters. Each calls Enemy.ProcessAttackResult first
(+0x0f), then tests HasAuthority, that result's signed DamageDone > 0, the
victim's live Character.HP <= 0, own authored DamageCreatorOnKO, and current
Creator nonnull. Does not test IsKO, just-died, positive raw attack damage,
last attacker, current state, or global defeated count. Reads Creator
again, resolves its own CreatorDamageAttack.GetAttack(), generates DamageInfo
with this defeated actor as the owner, then calls Creator's virtual
ApplyAttack(defeated, 0, generated, 0), discarding the return. Metadata names
the indices attackBoxIndex and vulnerabilityBoxIndex. This is normal boxed
dispatch without manually testing broadphase, **not** direct boxed bypass
or a generic kill-message effect. Character.ApplyAttack marks direct=false
and has ordinary box-specific parry/block handling. No fabricated flag that
this can only run once. No null attack fallback; fail closed if binding lacks
the exact authored attack.

AttackResult.DamageDone is an engine int field. Game Character's successful
ordinary InternalHurt writes previous CurrentHP minus new live CurrentHP at
+0x00e1..0x00ea, before the base result application. It is not the later
reactive HP read, generic DidDamage predicate, nor numeric armor HP loss.
After the base handler, the extra subtype uses current live HP for the
separate <=0 test. Reset does not clear a once-per-KO latch; no such guard
appears in either override. Do not copy these rules into a global #76 hook,
outgoing attack callback, Charge/Sliding code or shield-block handler.

Prep: original typed readers already retain both CreatorDamageAttack
(D_ATTACK nested reference) and DamageCreatorOnKO (FLAG) in ordered
EnemyRusher/TrooperShield tails; that alone does not prove live emitted
attack/reference or creator binding. Rusher/Shield also have independent
CanHitNewVictim overrides; those change new-victim eligibility in common
ShouldIgnoreAttack, aren't synonymous with dispatch gates here, and require
their own verified owner. No global bypass of native frozen guard.

Native opt-in route: source/enemy.c:3421 is the existing derived-after-base
victim result owner, normally inside the synchronous processing at
source/character.c:1278 before MSG_ATTACK_RESULT and challenge observation.
That native wrapper currently computes HP loss locally and passes no signed
DamageDone in AttackResult (combat.h). Closest faithful hook must carry
confirmed ordinary incoming HP delta into the subtype callback phase from
its original owner, **not** read pending result, rerun damage or reconstruct
from enum. source/combat.c:35 damageInfoGenerate owns the real new attack ID;
source/character.c:1370 charApplyAttack is the boxed native route for a
supported Character recipient. Cannot assume all source Creator objects are
Characters, infer attack equivalence from name, or call charApplyAttackDirect.
The only current source/enemy.h Creator storage is the native Enemy pointer
for existing stock spawners, not dynamic GameObject2d semantics. Native
recipient override parity and typed identities still have to be proven
before enabling this adapter. No actor registry, scheduler, second damage
constructor or native changes were added.

Source-only handoff. No build, tests, exports or pushes.

The [unapplied result transport](marvel-creator-ko-result-transport.md)
carries the signed value across the one proven native Hurt and post-base
sequence without extending the shared result layout. It supplies no
typed actor/recipient binding or fallback result.
