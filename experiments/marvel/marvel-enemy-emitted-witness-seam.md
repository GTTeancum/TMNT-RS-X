# Opt-in emitted Enemy row provenance, ordinary room objects only

Staged isolated `marvel_enemy_emitted_witness.py`, analogous to prior
projectile pack observation but not tied to its kind or pooling rules.
This stitches **existing accepted emissions only**, with no new actor
mapping and no change to any ordinary LVL bytes. It emits only private
in-process opaque 32-byte source witnesses, actual output ordinals, and
compressed/uncompressed SHA-256 digests from the existing output.
No extra JSON or raw assets are written, cached, returned or published by
the helper. Native stock exporter/packer untouched.

## Real insertion sequence, intentionally unapplied

1. At LevelExport.cs:389–408 the actual C# ordinary object producer
   has live GameObjectData and its concrete type at their **emitted** JSON
   ordinal (skips null GameObject). Capture the existing trusted typed
   origin here; match the exact finalized export-input digest, export
   document number and that physical occurrence. This must be from a
   live provenance provider comparing actual cooked origin and product
   mount, not a JSON-only callback that returns a name-based guess.
2. pack_level.py:207–215, only for opted-in ordinary source locators:
   compute the input SHA-256 over the **same bytes parsed**, then after
   JSON parse and before `without_spawned`/merge call `observe_input`
   with real pre-filter document/object ordinals. Store an ephemeral
   dictionary identity only for this pack invocation. Actual merge
   (184–195) preserves ordinary dictionary identity, so a later copied,
   dropped or replacement dictionary cannot inherit proof. Do not
   use the other raw-room reread at line 221 as the source authority.
3. At 972–973 after actual object append, call `observe_emission` with
   that exact live row dictionary, `oi`, `kind`, `data`, current
   `len(enemies)`, and `oi>=scene_count`. Kind 1 and the just-appended
   Enemy data index are the actual pack branch at 427/683, not reconstructed
   from a type keyword. The hook rejects requested filtered rows,
   duplicate occurrences/emitted indexes/tokens, copied dictionaries,
   mutated class, non-Enemy outputs and all pooled/synthetic routes.
4. At existing packed output construction reuse exactly
   `header+joined sections` then the normal LZ11 result; compute both
   hashes of the actual buffers, privately stage the proof. No pass on
   missing/failing required observations. Keep ordinary writes (using the
   same compressed bytes) and title-card machinery unchanged; make the
   sideband available to the caller **only** after original pack successfully
   completes, including final title-card step. No extra CLI, sidecar,
   generated native data or stock output change is proposed. Nothing
   writes, exports, packs or loads merely by importing the witness module.
5. Use verifier only after actual native parser has accepted the level,
   from the real object branch (game.c:1317–1335) with `oi`, kind and
   `o->data`. Validates exact decompressed bytes and a unique relation.
   This source-only Python helper is a prep/review verifier, **not**
   native runtime code; native product activation must attest that these
   are its exact loaded bytes and register its actual Enemy at that
   same visit. No pointer/hash-only identity or cached proof across level
   or template lifetimes. A successful digest by itself is not acceptance.

## Remaining hard blocker

The existing ENEMY_ATTACKS writer dispatch still has no legitimate Marvel
target class materializer. So real requested Marvel typed Enemy rows cannot
currently satisfy the witness: this is an honest unverified bridge until
an actual producer emits them. This helper explicitly never supplies
an authored proof, dispatch branch, surrogate type or stock fallback.
The existing projectile pool proof remains separate; this deliberately
does not bootstrap pooled Enemy lineage. No build, test, execution,
export or push.
