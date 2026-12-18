# Existing damage-copy lifetime and the Player nullable override

**The live native hit can already represent present-zero**, with no field,
record-version or layout change. `source/combat.h:65–90` has a raw float,
explicit `hasDamagePlayer` and `damagePlayer` float. `character.c:940–945`
uses the bool, not value positivity, to choose the Player override (after
TMNT-specific mutation fallback; not a Marvel evaluator). A selected cap at
actual HP=1 writes true/0.0 without touching raw damage. A non-Player cap
writes raw and leaves the existing override pair intact. A missing override
is never inferred from a stored zero.

1. **Setup**: `combat.c:36–54` initializes a newly generated hit and sets the
   optional pair only for a strictly positive authored AttackStats Float32.
   That's separately what managed `DamageInfoEx.Setup` 0x005b–0x0074 does
   (skips <=0 and unordered). A zero in `LvlAttack.damagePlayer` is therefore
   not an authored nullable zero that needs a new file representation. Do not
   change generator/loaders to treat authored zero as present. Existing
   native reset/refresh (`combat.c:88–95`) resets `hasHit` and possibly ID,
   not the pair; no regeneration or ID allocation belongs in a cap clone.
2. **Original result vs local work**: boxed/direct `character.c:1382,1451`
   snapshot the original by value before taking the actual Hurt branch.
   `internalHurt:1314` has a separate stack `DamageInfo dmg = *dIn`.
   Pointer fields (actual owner and authored AttackStats) remain shared
   borrows. Native already sets true/float at 1319–1320, then hands `&dmg`
   to synchronous const virtual `hurt` at 1325. No clone pointer should
   escape. Current native query/result logic can still inspect `dmg` before
   function exit; result/pending handoff (`1278–1286`) uses the untouched
   result-owned value, not the local copy. Native result snapshots are not
   proof of managed object reference alias/id behavior.
3. **Marvel reuse seam**: use the prior exact selector on the actual
   original-evaluation/typed route, write only to the existing native local
   copy *after* selected shallow clone and fresh virtual HP observation;
   existing virtual Hurt consumes the same pointer synchronously.
   Companion `.inc` implements only that already-established native field
   write. It is optional and unapplied. Consult `MARVEL-NO-KO-CAP.md` for the
   distinct forced-KO and existing nullable source semantics.
4. **Unbound**: The Marvel effective provider must read these two fields
   from each actual hit passed to it, including the clone, not source-row
   DamagePlayer or cached provenance bytes. Eligibility reads the original
   hit and base Hurt evaluates the clone again. Native mutation fallback,
   Player/Enemy subclass wrappers and their overrides are not inferred
   Marvel-compatible. Current const/vtable route does not expose the managed
   force-immediate property mutation on the clone, reinforced-health state
   and final result phases, or shared managed type/ref/list lifetime. Keep
   those separate, unsupported, not simulated by altering this helper or
   replacing virtual Hurt.

Static source review only. No build, tests, execution, format changes, or push.
