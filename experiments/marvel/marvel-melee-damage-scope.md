# Which typed damage gaps are Marvel scope?

**Recommendation:** keep the existing TMNT collision/ordinary-melee path;
defer cap-specific native integration and generic collision fixes. Keep
one explicit typed-damage dependency for true Marvel status/elemental
mechanics, reusing existing hit/Hurt phases instead of rewriting them.

## Definite blocker beyond ArmorNoKO: Cosmic Hold end-to-end

The native Character freeze component, Player recurring damage, and
reaction enums are not substitutes for Marvel's Character-level type-4
status and per-hit residual. The source uses three distinct owners:

1. `DamageInfoEx.Setup` 0x00f2–0x00fe resolves the actual damage type;
   0x013b–0x0147 copies its CanInflictCosmicHold into the **per-hit flag**.
   This is true setup provenance, not the current hit type re-read at
   result time. `DamageInfoEx.set_DamageType` is only a backing-field
   store; changing the current type does not automatically update this
   flag (or the analogous slow/sonic flags).
2. `Character.ProcessAttackResult` 0x0064–0x009c independently resolves
   the **source AttackStats'** authored DamageType for FX and requires real
   DidDamage + typed source attack/type. Hold at 0x0130–0x0180 uses the
   **stored hit flag**, real virtual victim predicate, and residual-ID
   exclusion. Thus *admission* can use narrow genuine hit/attack facts
   even without transporting a complete effective-type object on every
   ordinary melee collision. It cannot be inferred from the native
   DamageType enum or the current type's flag alone.
3. 0x0185–0x01f3 deliberately clones the actual hit's **current** DamageType
   for the residual, disabling cloned DoesKnockdown and FreezeDuration,
   and separately clears the hit IsKnockdown. Every real later damage
   evaluation of that residual reads its actual live type's Elemental
   via GetEffectiveDamage; no native enum, original-row re-resolution,
   generic freeze or hit flag can fill this. A truthful Hold implementation
   therefore still needs actual typed residual producer/retention and
   base virtual hit/evaluator hooks. This is a status-specific dependency,
   not a mandate to correct every collision/cap branch first.

## Related typed effects: distinguish setup copies from live reads

| Effect/fact | Actual source evidence | Disposition |
|---|---|---|
| Elemental weakness/resistance, Sonic stagger affinity | `DamageInfoEx.GetEffectiveDamage` 0x0063–0x00a4 uses live DamageType.Elemental with Enemy masks; 0x00ca onward uses live stagger/team-up, etc. Native `character.c:940–962` uses its difficulty/mutation/survival/rank policy, not those element fields. | Marvel product delta vs current native; can retain the existing arithmetic leaf behind real typed provider, and scope enablement to verified Marvel paths. Can't claim every component is unique vs original desktop TMNT without that reference. |
| Sonic stagger and slow admission | Setup copies Sonic bit8 and slow into flags (0x0114–0x0136); ProcessAttackResult 0x00a1–0x012a uses flags plus real Sonic victim guard. Enemy guard additionally checks reaction armor and resistance bit8. Slow duration/FX come from authored source type. | Candidate product status delta, not evidence of every hit needing a freshly resolved live type at receiver time. Native full equivalent or original desktop-TMNT difference not proven. Don't implement from enum/name similarity. |
| Fire on weakness | ProcessAttackResult 0x01ff–0x024c reads **current hit type** bit4 and victim's actual fire weakness before its authored-source FX/status. Enemy fire weakness reads mask bit4. Native Burn is a separate native Player reaction path, not proof of same lifecycle. | Second direct live-type consumer beyond armor/Hold. Prioritize only when real typed fire/status semantics are in scope; compare against desktop TMNT before classifying whole burn system as Marvel-only. |

## Generic compatibility or optional

- Attack-slot lifetime, base/direct hit guards, virtual target ownership,
  vulnerability selection and remembering a collision's original hit are
  ordinary collision plumbing. Managed ParisEngine keeps the original
  object through dispatch; native reselects or uses fallback value. This
  is a real implementation difference, **not** proof of a Marvel-only
  behavior or how original desktop TMNT behaves. Leave generic collision
  alone unless a proven Marvel-specific path actually needs a narrow hook.
- ArmorNoKO cap already has the native local-value/Hurt pattern; Marvel's
  true typed armor effect and live arithmetic differ, but cap-specific
  adaptation is not prerequisite to Hold admission. Do not prioritize
  force-KO/reference/pending-result reconciliation to call the product
  delta complete.
- Remaining unbound: live produced-hit flag/type, proven incoming result
  successful-damage semantics, source FX/type link, residual lifecycle,
  exact victim/virtual Hurt compatibility, and per-hit arithmetic provider.
  Old typed source prep resolves data, not these native owners. No claim of
  end-to-end behavior from the isolated leaf, and no original TMNT managed
  baseline available in this pass.

Static only; no tests, build, native edits, or push.
