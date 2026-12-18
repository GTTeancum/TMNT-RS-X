# One concrete missing binding: the fixed body's authored flight facts

Staged a small unapplied patch against the **existing prep-only**
`MarvelCharacterManagerCapture.cs`, not a new provider/capture process.
It adds Flying and CanDoubleJump to the very same resolved CharacterInfo
record already visited in true CharacterManager order. Neither value
selects an actor or says it is currently flying. No export, pack field,
test, or installation involved.

## Why this projection is exact

- Owned ParisSerializers CharacterInfoReadWriter reads independent Booleans
  immediately before calling CharacterInfo.set_CanDoubleJump (0x0225) and
  set_Flying (0x041c). Game.exe getters are backing-field reads. Snapshot
  them directly while visiting the existing verified global content owner,
  do not infer from name/animation, disabled counterpart, era, hero type,
  ordinal raw scan, or native character flag.
- The real GamePlayerHeroInfo.CharacterInfo getter reads bounded signed
  CharacterIndex into actual CharacterManager.Characters (0x000c–0x0034);
  out of range returns genuine absence. **CatalogIndex from the visited
  list** is the correct key. CharacterInfo.CharacterIndex follows its
  CharacterID lookup rather than emitter/file ordinal. The capture
  preserves existing observed order and checks; no new ID, sort, omission
  or export format. False is the observed value on a valid row; no row
  is not false.
- Player.SetPlayerInfo attaches fixed Heroes[PlayerIndex], then that
  record's CharacterInfo to the actor. The seat's CurrentHeroIndex is
  the display/control selector, not the row for this fixed body. Movement
  source Toggle/quick eligibility should read this actual actor-bound
  CharacterInfo. Base virtual CanQuickToggleToFlightHero uses
  !CanDoubleJump for a real row (returns true for missing info, but the
  actual caller separately rejects missing info). Neither field should be
  exposed as an approved virtual result for unknown overrides.

## Native path and what remains unbound

TMNT native already constructs real Player under playerInit and admits
it via sceneAdd; that Player holds a TchrCharacter pointer and authored TMNT
canDoubleJump field (include/character_format.h:93). It has no source
Marvel catalog-key/type provenance. Native Scene.players is a flat control
view, not proof of fixed hero-slot identity. Optional Marvel Scene participant
registry supplies actor/participant/fixed slot, its fixed-slot roster
lookup resolves actual retained record, and partner policy compares
selection separately. **Join at actual fixed actor adoption/SetPlayerInfo
equivalent, not on every frame or by the seat representative:** read
native actor→fixed slot, verify retained hero record for that same seat and
slot, then its actual CharacterIndex into prepared manager-order rows.
Reuse that immutable row projection for authored traits for as long as
the real owner stays bound; remount on genuine reset/reassignment, not
on ordinary change of selected index. A lifetime proof must join the
native cooked actor/template to that same record before binding. Native
`p->chr->canDoubleJump` alone cannot prove either trait.

Existing value-only optional modules do not create the concrete retained
hero owner, actual cooked actor/row registration, or field transport from
prep to the runtime. Thus no false “provider installed” claim, no second
registry/participant table, and no live changes to flight/input/physics.
Unapplied patch paths are relative to the folder containing the existing
prep capture; native and private worktrees left alone. Source-only, never
executed, compiled, exported, tested or pushed.
