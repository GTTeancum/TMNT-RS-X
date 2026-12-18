# Base Character ArmorNoKO cap: source-only handoff

- Managed `Character.InternalHurt` saves the early result HP independently,
  then evaluates the original incoming hit against the actual victim. The
  ArmorNoKO term short-circuits on the actor flag, otherwise uses actual
  `CurrentAttack.AttackerEffect` (own typed row, not incoming attack or a
  native enum cast). CanBeArmored is false only for a Player in attack
  Recovery. This veto does not read active attack armor, reinforced HP,
  permanent armor, body shield, or the reaction result.
- The cap is selected when a fresh virtual CurrentHP converted to float is
  less than or equal to the already-computed effective physical damage
  (unordered exits too). Clone and compute a fresh virtual CurrentHP minus
  one in signed 32-bit wrapping arithmetic, then convert to float. This is
  not max-zero policy, integerized lethality, or damage-type CanKO.
  `SetDamage` uses the actual Player role: Player gets a present nullable
  override, including zero; for other victims only the raw value changes.
- `DamageInfoEx.Clone` is MemberwiseClone. Only the local incoming argument
  changes, not AttackResultEx's original DamageInfoEx. The optional forced
  KO arm is an **else**: skips on selected no-KO cap; otherwise it shallow
  clones and overwrites raw matching fresh CurrentHP, and sets HideValue on
  the result-owned original. The leaf neither implements nor enables forced
  KO. Do not mutate or deep-clone AttackStats/DamageType; normal downstream
  behavior on the local copy is still real.
- The local capped copy is passed to the actual virtual DamageInfo-based
  Hurt, after reinforced-state snapshots. Base `Character.Hurt` **recomputes**
  effective damage from that copy, then integerizes and applies actual
  immediate/forced damage, reinforced armor and virtual integer Hurt. Thus
  raw HP-minus-one is not necessarily final HP loss and does not promise
  survival under multipliers. Do not adjust the raw input to compensate.
- Native `source/character.c:1310–1326` already has the corresponding local
  DamageInfo value copy, raw/player pair, and shared virtual `c->cvt->hurt`.
  This is an opt-in term replacing only the native cap branch once the actual
  managed provenance/evaluator/current-HP/actor phase and downstream virtual
  route are bound. Retain the shared return flow and default TMNT behavior.
  Native `charHurt` at 984–999 is not an exact replacement for every Marvel
  virtual Hurt/reinforced/typed property callback; do not bind unsupported
  actor subtypes or claim end-to-end parity. This visitor does not patch any
  native call site.

Static anchors: managed InternalHurt 0x0016–0x0029 (initial HP and effective
points), 0x002a–0x0061 (actor/effect/phase/float threshold), 0x0063–0x0085
(local clone only), 0x0087–0x00b1 (forced-KO else), 0x00b6–0x00dc
(reinforcement snapshots and actual virtual Hurt), DamageInfoEx.SetDamage,
DamageInfoEx.Clone, Character.get_CanBeArmored and the two Character.Hurt
overloads. Source-only; nothing compiled, tested, run or published.

The [native cap call boundary](marvel-native-armor-no-ko-call-boundary.md)
and [scoped effective-type borrow](marvel-native-cap-provenance-lifetime.md)
preserve the working copy's own raw and presence-tagged fields. A live
effective type must be observed separately from authored AttackStats.
No pointer-keyed registry or native vtable change is introduced.
