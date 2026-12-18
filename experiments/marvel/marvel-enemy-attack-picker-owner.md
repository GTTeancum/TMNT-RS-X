# Ordinary fresh settings picker on the one shared RNG

Game.exe Enemy.GetRandomAttack accepts actual settings family/category,
reaction and depth policy. It clears the actor's reusable candidate list
and total, then RecomputeAttackChoices appends accepted melee entries
in authored index order, followed by ordered ranged entries, when their
respective category bits (2,4) are requested. AddValidAttackChoices pairs
the exact row ordinal to the mutable instance clock. Only result enum
0 from IsAttackValid appends. Native slot/token, AttackList and Scene RNG
are reusable, but no live native typed EnemyAttackSettings candidate
builder currently exists. StoneWarrior/Foot variants choose fixed fields,
not this path.

The real filter is not selected-at-earlier-tick memory: get base reaction
chance, reject positive entry cooldown and base chance <=0, special actual
grab-state index 6 (target in grab reaction or attacker not fully visible
if a target exists), nonzero reaction masking, actual virtual
TryGetAttackChoiceModifiers, eligible PrioritizeDelay/entry PriorityTimer
and ExtraChancePrioritized, then IsGoodForTarget (current typed owner,
target, depth/slot/flight/ground/direction/HP conditions). Getter method
ordering and virtual actor branches remain the actual caller's concern.
EnemyAttackSettings.GetChance tests reaction flags in 8,16,32,64 order:
32 returns **ChancePostGrudgeReaction**, not the similarly named
ChanceProximityReaction property. Accepted modifier-produced weights <=0
must not be omitted: acceptance result and weight sign differ.

If fresh list empty, GetRandomAttack returns null without a weight draw.
Otherwise exactly one managed ParisMath inclusive integer request from
0 through total chance (EnsureAscending handles negative total); converts
the draw to float. GetAttackByChance uses earliest positive weight when
bucket <= float(weight), not strict less-than; subtract every traversed
signed weight including nonpositive. Last actual entry is fallthrough,
not last positive item. Even a valid zero total consumes one inclusive
request. The opt-in leaf preserves this ordinary branch and excludes
exceptional signed overflow and the max-int Random.Next fast route.
Typed callbacks must use existing sceneRandomInt (the shared scene/global
RNG in source/scene.c), not a local generator or diagnostic draw.

Caller phases are discrete:

1. TrySelectNextAttack return for positive check timer **or no current
   target** preserves actual prior pending choice/timer without any
   range, weight, delay or ring calls. Once admitted, GetRangeCategory
   uses actual corner/seek-failure. If neither, far and has ranged with
   current target consumes one uniform draw and chooses melee versus
   ranged via authored chance; near/fallback noncornered can use both.
   Cornered/seek-failure selects melee without this draw.
2. Eligible choice query above. Write result to the pending Settings
   (including null) before drawing the appropriate next-check delay.
   Present uses authored AttackSelectionDelay, then adjusts combat ring
   layer from chosen settings. Absent uses real failed-selection delay
   and no layer change. Both delays use that same stream and call order.
3. SelectAttackState rechecks target compatibility and can replace
   pending choice via same-group ordered fallback or clear it. Actual
   commit updates per-entry cooldown, committed Settings and step, then
   clears pending/timer. No second selection or RNG by native attack
   animation; a previous committed AttackStats cannot be new pending.

The helper supplies bounded **fresh collection + weighted leaf** with a
caller-owned temporary list and current typed admission callback. No live
provider, selector owner, range/clock scheduler or RNG implementation is
added; native product remains unavailable. Dynamic virtual filters,
typed ordering, ring transition and timing must be bound before mounting;
don't substitute the old fixed Bug fixture. No build/test/export/push.

[Target eligibility](marvel-enemy-attack-target-getters.md) samples actual
typed row conditions and body facts; it does not acquire slots, choose
an attack, or write a target. The native clock is not yet proven to
match the original ground grace interval.
