# Carry the actual signed result into a product aftermath

Pinned native source/character.c:1310 InternalHurt snapshots CurrentHP before
damage resolution, performs one virtual Hurt at :1325, then classifies the
result. Match the original Character.InternalHurt +0x0016/0x00d7/0x00ea:
subtract CurrentHP immediately after the successful virtual Hurt, before
classification or delivery. Native AttackResult in combat.h has no DamageDone
field. internalProcessAttackResult :1278 computes an existing distinct
prevHP - raw c->hp for Challenge; that late value is not the source
DamageDone contract. Block :1487 calls the result virtual directly; slip and
poke reach :1278 but never take this successful Hurt edge. None should enter
the scoped producer. Native shared DamageInfo and result layouts need no edits.

The unapplied patch forwards only an ordinary synchronous direct-owned HP
result, captured before/after actual Hurt on the same invocation. HurtOwner
aliasing is excluded both before and after; this is not a universal result
field. Model the managed unchecked subtraction inclusively without signed C
overflow. A stack-only value follows this invocation through the existing
dispatcher, and is handed by value to exactly one compile-gated callback
after native virtual victim ProcessAttackResult and before generic result
broadcast/Challenge observation. This corresponds to calling the real
TrooperShield/EnemyRusher override aftermath after Enemy (not calling a
different generic attack or rerunning Hurt). Nested calls keep their own
scalar, no registry, global mutable currently-processing victim, timer, or
retained pointer. Existing legacy callback, challenge counter and result
broadcast are untouched. The compile flag must stay off until the product has
the actual typed receiver identities through the post-base reentrant entry,
correct native virtual recipient/attack bindings, and guarantees this entry
is the existing single Enemy result dispatch. Missing identity is unavailable
and must not infer broad OBJ_ENEMY, a substitute subclass, or raw attack data.

Only the ordinary local successful Hurt path is covered. Nonlocal replicated
results and typed virtual HP differences are unbound. No codec, deployed
callback, new registry, compilation, testing, pushes or runtime executions.
