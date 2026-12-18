# Marvel-only delta: Cosmic Cubes and Vault

Reuse the native TMNT pickup and save infrastructure. The first addon
contains only Marvel's distinct pickup-ID ledger, authored TeamRank
currency awards and Vault GUID unlock rules. It intentionally does not
encode save files or replace pickup actors, input, menus, UI or rendering.

## Both sides of the boundary

- TMNT main f9c48820, `source/save.h`: the native save stores stage
  challenge/cameo/collectible GUIDs and per-hero score, power level and
  Survival crystals. It already supplies SaveGuid and native
  persistence helpers. Those records do not represent Marvel's
  string-identified Cosmic Cubes or GUID-identified Vault purchases.
  No Marvel fields are added to the TMNT save layout.
- Marvel Game.exe, `CosmicCubeID.RefreshIndex` and
  `SaveGame.AddCosmicCube`: the emitted string ID must first exist in
  GameSettings.CosmicCubePickups, then is added once. The after-pickup
  award uses the real current save and increments the collection stat
  only when the ID is not already recorded, even where AddCosmicCube
  subsequently declines to add an invalid ID.
- `SaveGame.GetCosmicCubeUnlockedCount / GetCosmicCubeUnlockedByTeamRank`:
  total is stored pickup count plus authored reward enum 1 for each rank
  index strictly below current rank. The cheat substitutes the Vault item
  count. `GetCubesSpent` counts Vault GUIDs; it is not a second counter.
- `SaveGame.IsCosmicVaultCubeUnlocked / UnlockCosmicVaultCube`:
  visibility has its own cheat override; granting deduplicates and only
  accepts a GUID present in the authored Vault list. Optional stat update
  happens after insertion. This is not the menu's purchase-affordability
  rule; that remains a separate source edge.

The host supplies actual profile storage, loaded catalog, current-save
identity, rank and event bindings. Stats use explicit Marvel semantics, not
raw managed numeric IDs routed over the native TMNT bus. No owned catalogs,
data or binaries committed; C not compiled or run.

`marvel_delta_vault_catalog.c` binds only the corresponding authored fields
from the existing typed settings visitor: `CosmicCubePickups.Value`,
`CosmicVaultItems.ID`, `TeamRanks.Reward`, in stored row order and only
after confirmed parser EOF. There is no separate raw settings reader or
hardcoded authored cube, item, rank, or stage list.

The authored `TeamRanks.XPRequirement` field binds in the same order as the
reward flags. `GameSettings.ConvertXPToTeamRank` returns the index of the
first requirement above actual saved team XP, or the list length when they
all pass. The Vault menu computes expendable cubes as
`max(earned - spent, 0)` and allows the selected unlock only on a held,
active Accept after **strictly more than one second**. The helper consumes
the existing menu's elapsed hold. Actual selected Vault item, input tick,
sound/animation and post-unlock RequestSave remain in the native menu/save
owners. This does not introduce an extra clock or rewrite the menu.

## Corps Files seen state

The TMNT TSAV v4 owner has no equivalent character/music dossier view
history. Marvel's independent seen GUID ledger is distinct from its
Cosmic Vault purchases: `CorpsFileSelectionItem.IsUnlocked` checks the
row's authored unlocking Vault GUID against the cached menu save, while
`IsNew` checks the row's own Corps File GUID against that save. No cached
save yields false for both. The selection owner starts its highlighted
animation before evaluating new and then unlocked. If both qualify, it
uses the current local host's save, checks exact authored file membership
and appends only if unseen, then requests a save even if the actual host
already had that file. `SaveGame.Read` reuses the same authored-membership
setter without requesting a write.

`marvel_corps_seen.[ch]` provides this narrow adapter. It reuses the Vault
unlock predicate and native SaveGuid type, without adding a renderer,
touching TMNT's TSAV, or inventing a Marvel save codec. Native profile,
row metadata and UI/save owners still must supply the actual bindings.
This source was not compiled or tested.

The prep visitor now projects both identities from each actual typed
`CorpsFileInfo` base record, in authored row order. The unlocking GUID
comes from the **second** assignment in `CosmicVaultItemIDReadWriter.Read`
(the derived setter replaces the ID read by its base); using the first
value can lock the wrong row. The projection does not modify the reader or
supply a runtime codec. It emits no catalog values into this repository.
